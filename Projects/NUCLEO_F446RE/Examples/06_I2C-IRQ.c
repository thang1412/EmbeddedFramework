/**
 * @file    06_I2C-IRQ.c
 * @brief   I2C interrupt-driven transfer example for NUCLEO-F446RE.
 * @ingroup project_nucleo_f446re_examples
 */
#include "stm32f446xx.h"
#include <stdio.h>
#include <string.h>

/*
 * I2C1 master command link to an ESP32-S3 I2C slave at 7-bit address 0x68,
 * driven by interrupts instead of polling.
 * PB8 --> I2C1_SCL, PB9 --> I2C1_SDA (AF4, open-drain, pull-up).
 * PC13 --> button on falling-edge EXTI, one press runs one command.
 * Wiring: PB8 <-> GPIO5 SCL, PB9 <-> GPIO4 SDA, common GND, 4.7k pull-ups.
 *
 * This is the command protocol of 05_I2C.c, but every transfer runs through the
 * interrupt API: I2C_MasterSendDataIT / I2C_MasterReceiveDataIT only start the
 * exchange and return, the event ISR (I2C1_EV_IRQHandler) walks the address and
 * byte phases, and I2C_ApplicationEventCallback reports the end so main can move
 * on. One command is a write transaction (command code + arguments) then a read
 * transaction (the ACK/NACK byte and the data of a read command); the bus is
 * never touched directly, only the driver API is used.
 */

/*
 * @I2C_PROTOCOL
 * Command codes and response bytes of the slave protocol
 */

#define I2C_CMD_LED_CTRL		0x50U
#define I2C_CMD_SENSOR_READ		0x51U
#define I2C_CMD_LED_READ		0x52U
#define I2C_CMD_PRINT			0x53U
#define I2C_CMD_ID_READ			0x54U
#define I2C_ACK					0xF5U
#define I2C_NACK				0xA5U
#define I2C_FRAME_MAX			32U
#define I2C_LED_PIN				9
#define I2C_ID_LEN				10U
#define I2C_CMD_COUNT			5U

/*
 * @I2C_ADDRS
 * Own address of this master (never addressed, only kept for I2C_Init) and the 7-bit
 * address of the ESP32 slave
 */

#define I2C_OWN_ADDR		0x61U
#define I2C_SLAVE_ADDR		0x68U

// global shared variables between main code and the I2C event callback (ISR context)
static uint8_t volatile g_button_pressed = 0;
static uint8_t volatile g_tx_done = 0;
static uint8_t volatile g_rx_done = 0;
static uint8_t volatile g_i2c_error = 0;

// debounce busy-wait: same iteration count as the 1000000/4 delay() of the other button demos
#define BUTTON_DEBOUNCE_LOOPS		250000U

/* @brief Busy-waits so the button contacts settle and the slave can prepare its answer. */
static void delay(void)
{
	for (uint32_t i = 0; i < BUTTON_DEBOUNCE_LOOPS; i++)
	{
	}
}

static I2C_Handle_t I2C1Handle;

void EXTI15_10_IRQHandler(void);
void I2C1_EV_IRQHandler(void);
void I2C1_ER_IRQHandler(void);

static void I2C1_GPIOInits(void)
{
	GPIO_Handle_t I2CPins;

	I2CPins.pGPIOx = GPIOB;
	I2CPins.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_ALTFN;
	I2CPins.GPIO_PinConfig.GPIO_PinAltFunMode = 4;
	I2CPins.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_OD;
	I2CPins.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_PIN_PU;
	I2CPins.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;

	// scl: PB8, AF4
	I2CPins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_8;
	(void)GPIO_Init(&I2CPins);

	// sda: PB9, AF4
	I2CPins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_9;
	(void)GPIO_Init(&I2CPins);
}

static void I2C1_Inits(void)
{
	I2C1Handle.pI2Cx = I2C1;
	I2C1Handle.I2C_Config.I2C_AckControl = I2C_ACK_ENABLE;
	I2C1Handle.I2C_Config.I2C_DeviceAddress = I2C_OWN_ADDR;
	I2C1Handle.I2C_Config.I2C_FMDutyCycle = I2C_FM_DUTY_2;
	I2C1Handle.I2C_Config.I2C_SCLSpeed = I2C_SCL_SPEED_SM;

	(void)I2C_Init(&I2C1Handle);
}

static void Button_GPIOInits(void)
{
	GPIO_Handle_t GpioBtn;

	// the onboard button on PC13 is the send signal: pulled up, so the press is a falling edge
	GpioBtn.pGPIOx = GPIOC;
	GpioBtn.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_13;
	GpioBtn.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_IT_FT;
	GpioBtn.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;
	GpioBtn.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_PIN_PU;

	(void)GPIO_Init(&GpioBtn);

	// GPIO_Init maps PC13 onto EXTI line 13, so the falling edge raises the EXTI15_10 IRQ
	(void)NVIC_IRQPriorityConfig(IRQ_NO_EXTI15_10, NVIC_IRQ_PRI15);
	(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10, ENABLE);
}

/* @brief Enables both I2C1 interrupt lines: the event line walks the transfer and the
 *  error line reports BERR, ARLO, AF, OVR and TIMEOUT, so both are needed. */
static void I2C1_IRQConfig(void)
{
	(void)NVIC_IRQPriorityConfig(IRQ_NO_I2C1_EV, NVIC_IRQ_PRI0);
	(void)NVIC_IRQInterruptConfig(IRQ_NO_I2C1_EV, ENABLE);

	(void)NVIC_IRQPriorityConfig(IRQ_NO_I2C1_ER, NVIC_IRQ_PRI0);
	(void)NVIC_IRQInterruptConfig(IRQ_NO_I2C1_ER, ENABLE);
}

/* @brief Reports whether the response byte is the ACK of the slave protocol. */
static uint8_t i2c_verify_response(uint8_t ackbyte)
{
	if (ackbyte == I2C_ACK)
	{
		return 1U;
	}

	return 0U;
}

/* @brief Sends the request over I2C IT and blocks until the callback reports the end. */
static uint8_t i2c_write_it(const uint8_t *pRequest, uint32_t ReqLen)
{
	g_tx_done	= 0U;
	g_i2c_error	= 0U;
	// keep asking until the driver accepts the start (a previous transfer must be finished)
	while (I2C_MasterSendDataIT(&I2C1Handle, (uint8_t *)(uintptr_t)pRequest, ReqLen,
		I2C_SLAVE_ADDR, I2C_DISABLE_SR) != I2C_READY)
	{
	}

	// the ISR sets g_tx_done on I2C_EV_TX_CMPLT; an error aborts the wait so main cannot hang
	while ((g_tx_done == 0U) && (g_i2c_error == 0U))
	{
	}

	if (g_i2c_error != 0U)
	{
		printf("Error: write failed (err=%u)\n", g_i2c_error);
	}

	return g_i2c_error;
}

/* @brief Receives the response over I2C IT and blocks until the callback reports the end. */
static uint8_t i2c_read_it(uint8_t *pResponse, uint8_t RespLen)
{
	g_rx_done	= 0U;
	g_i2c_error	= 0U;

	while (I2C_MasterReceiveDataIT(&I2C1Handle, pResponse, RespLen, I2C_SLAVE_ADDR, I2C_DISABLE_SR) != I2C_READY)
	{
	}

	while ((g_rx_done == 0U) && (g_i2c_error == 0U))
	{
	}

	if (g_i2c_error != 0U)
	{
		printf("Error: read failed (err=%u)\n", g_i2c_error);
	}

	return g_i2c_error;
}

/* @brief One command as two IT transactions: write the request, read the response. */
static uint8_t i2c_command_it(const uint8_t *pRequest, uint32_t ReqLen, uint8_t *pResponse, uint32_t RespLen)
{
	// reject a frame that does not fit the scratch buffer, or one with no response byte to report
	if ((ReqLen == 0U) || (ReqLen > I2C_FRAME_MAX) || (RespLen == 0U) || (RespLen > I2C_FRAME_MAX))
	{
		return I2C_NACK;
	}

	//1. request transaction: START, slave address + W, the command bytes, STOP (all in the ISR)
	g_i2c_error = 0U;
	i2c_write_it(pRequest, ReqLen);
	if (g_i2c_error != 0U)
	{
		printf("command aborted on write\n");
		return I2C_NACK;
	}

	//2. give the slave time to parse the request and arm its answer
	delay();

	//3. response transaction: START, slave address + R, the ACK/NACK and data, STOP
	i2c_read_it(pResponse, (uint8_t)RespLen);
	if (g_i2c_error != 0U)
	{
		printf("command aborted on read\n");
		return I2C_NACK;
	}

	//4. dump the raw bytes of the answer, then report what the first one is
	printf("response(%u):", (unsigned)RespLen);
	for (uint32_t i = 0U; i < RespLen; i++)
	{
		printf(" %02X", (unsigned)pResponse[i]);
	}

	if (pResponse[0] == I2C_ACK)
	{
		printf(" ACK\n");
	}
	else if (pResponse[0] == I2C_NACK)
	{
		printf(" NACK\n");
	}
	else
	{
		printf(" unexpected\n");
	}

	return pResponse[0];
}

/* @brief CMD_LED_CTRL: command code, pin number and the on value. */
static void i2c_cmd_led_ctrl(void)
{
	uint8_t request[3];
	uint8_t response[1];

	request[0] = I2C_CMD_LED_CTRL;
	request[1] = I2C_LED_PIN;
	request[2] = 1;

	i2c_command_it(request, 3U, response, 1U);
}

/* @brief CMD_SENSOR_READ: command code and the analog pin number. */
static void i2c_cmd_sensor_read(void)
{
	uint8_t request[2];
	uint8_t response[2];

	request[0] = I2C_CMD_SENSOR_READ;
	request[1] = 0;

	if (i2c_verify_response(i2c_command_it(request, 2U, response, 2U)))
	{
		printf("sensor value: %d\n", response[1]);
	}
}

/* @brief CMD_LED_READ: command code and the pin number, the state comes back in the response. */
static void i2c_cmd_led_read(void)
{
	uint8_t request[2];
	uint8_t response[2];

	request[0] = I2C_CMD_LED_READ;
	request[1] = I2C_LED_PIN;

	if (i2c_verify_response(i2c_command_it(request, 2U, response, 2U)))
	{
		printf("led state: %d\n", response[1]);
	}
}

/* @brief CMD_PRINT: command code, a little-endian 16-bit length and the message bytes. */
static void i2c_cmd_print(void)
{
	static const char message[] = "Hello slave!";
	uint8_t request[I2C_FRAME_MAX];
	uint8_t response[1];
	uint32_t len = (uint32_t)(sizeof(message) - 1U);

	request[0] = I2C_CMD_PRINT;
	request[1] = (uint8_t)len;
	request[2] = (uint8_t)(len >> 8);
	memcpy(&request[3], message, len);

	i2c_command_it(request, 3U + len, response, 1U);
}

/* @brief CMD_ID_READ: no argument, the 10-byte slave identifier comes back in the response. */
static void i2c_cmd_id_read(void)
{
	uint8_t request[1];
	uint8_t response[1 + I2C_ID_LEN];

	request[0] = I2C_CMD_ID_READ;

	if (i2c_verify_response(i2c_command_it(request, 1U, response, 1U + I2C_ID_LEN)))
	{
		printf("slave id: %.*s\n", (int)I2C_ID_LEN, (const char *)&response[1]);
	}
}

int main(void)
{
	// index of the command the next press runs, walks the set and wraps at I2C_CMD_COUNT
	uint8_t command_index = 0U;

	//1. the button raises EXTI15_10 on the falling edge, main only runs the command
	Button_GPIOInits();

	//2. route PB8/PB9 to I2C1 SCL/SDA
	I2C1_GPIOInits();

	//3. program CCR/TRISE/OAR1 while PE is still cleared
	I2C1_Inits();

	//4. enable the I2C1 event and error interrupt lines before the peripheral
	I2C1_IRQConfig();

	//5. set PE: the bus can be taken from here on
	(void)I2C_PeripheralControl(I2C1, ENABLE);

	//6. ACK is set after PE, because the driver leaves it clear while the peripheral is off
	(void)I2C_ManageAcking(I2C1, I2C_ACK_ENABLE);

	printf("I2C1 master ready: SM 100kHz, slave 0x%02X, interrupt driven\n", I2C_SLAVE_ADDR);

	while (1)
	{
		//7. the button ISR only raises the flag, the command exchange runs here in thread context
		if (g_button_pressed)
		{
			//8. one press runs one command, the index walks the set in order
			switch (command_index)
			{
				case 0:
					i2c_cmd_led_ctrl();
					break;
				case 1:
					i2c_cmd_sensor_read();
					break;
				case 2:
					i2c_cmd_led_read();
					break;
				case 3:
					i2c_cmd_print();
					break;
				case 4:
					i2c_cmd_id_read();
					break;
				default:
					break;
			}

			//9. advance and wrap at the end of the command set
			command_index = (uint8_t)((command_index + 1U) % I2C_CMD_COUNT);

			g_button_pressed = 0;

			//10. re-arm the interrupt: the ISR disables it, so one press runs one command
			(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10, ENABLE);
		}
	}

}

void EXTI15_10_IRQHandler(void)
{
	delay();	// wait until the button de-bouncing is over
	GPIO_IRQHandling(GPIO_PIN_NO_13);	// clear the pending event from the exti line
	g_button_pressed = 1;

	// disable the interrupt: main runs the exchange and re-arms the interrupt afterwards
	(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10, DISABLE);
}

/* @brief I2C1 event interrupt: SB, ADDR, BTF, TXE and RXNE are all served by the driver. */
void I2C1_EV_IRQHandler(void)
{
	I2C_EV_IRQHandling(&I2C1Handle);
}

/* @brief I2C1 error interrupt: BERR, ARLO, AF, OVR and TIMEOUT are served by the driver. */
void I2C1_ER_IRQHandler(void)
{
	I2C_ER_IRQHandling(&I2C1Handle);
}

void I2C_ApplicationEventCallback(I2C_Handle_t *pI2CHandle, uint8_t AppEv)
{
	(void)pI2CHandle;

	if (AppEv == I2C_EV_TX_CMPLT)
	{
		// the request frame finished and the driver already generated the STOP
		g_tx_done = 1;
	}
	else if (AppEv == I2C_EV_RX_CMPLT)
	{
		// the response frame finished, so main can read the answer buffer
		g_rx_done = 1;
	}
	else if (AppEv >= I2C_ERROR_BERR)
	{
		// any error interrupt closes the transfer in the driver; only the code is
		// stored here, the message is printed in main context because printf is
		// not safe inside an ISR and garbles the console output
		g_i2c_error = AppEv;
	}
}
