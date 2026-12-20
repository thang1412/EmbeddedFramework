/**
 * @file    07_I2C-Slave.c
 * @brief   I2C slave example for NUCLEO-F446RE.
 * @ingroup project_nucleo_f446re_examples
 */

#include "stm32f446xx.h"
#include <stdio.h>
#include <string.h>

/*
 * I2C1 slave answering the command protocol of 05_I2C.c / 06_I2C-IRQ.c. The command
 * codes are the same on purpose: this board can stand in for the ESP32 slave, so the
 * master demos keep working against it without a change.
 * PB8 --> I2C1_SCL, PB9 --> I2C1_SDA (AF4, open-drain, pull-up), same wiring as the
 * master demos. PA5 --> LED; that pin is board specific, change I2C_SLAVE_LED_PIN.
 *
 * A slave cannot know the frame length in advance, the master decides when to STOP. So
 * request bytes are accumulated on I2C_EV_DATA_RCV, the frame is decoded on I2C_EV_STOP,
 * and the answer is served one byte per I2C_EV_DATA_REQ. The master ends a read with a
 * NACK, which raises I2C_ERROR_AF: that is the normal end of a slave transmission, not
 * a fault, so it only rewinds the response pointer.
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

/*
 * @I2C_SLAVE_LIMITS
 * Frame sizes: one buffer for the request, one for the answer, both bounded
 */

#define I2C_FRAME_MAX		32U
#define I2C_ID_LEN			10U

/*
 * @I2C_ADDRS
 * Own address this slave answers on the bus
 */

#define I2C_OWN_ADDR		0x61U

/*
 * @I2C_SLAVE_LED
 * The LED the CMD_LED_CTRL / CMD_LED_READ pair drives. Board specific.
 */

#define I2C_SLAVE_LED_PIN		GPIO_PIN_NO_5

/*
 * @I2C_SLAVE_FRAMES
 * Request length per command, used to reject a short frame before it is decoded
 */

#define I2C_LEN_LED_CTRL		3U
#define I2C_LEN_SENSOR_READ		2U
#define I2C_LEN_LED_READ		2U
#define I2C_LEN_PRINT_HEAD		3U
#define I2C_LEN_ID_READ			1U

// request frame, filled byte by byte while the master writes
static uint8_t g_rx_buf[I2C_FRAME_MAX];

// answer frame, built on I2C_EV_STOP and served on I2C_EV_DATA_REQ
static uint8_t g_tx_buf[I2C_FRAME_MAX];

// bytes in the request so far, and total / next index of the answer
static uint8_t volatile g_rx_len = 0U;
static uint8_t volatile g_tx_len = 0U;
static uint8_t volatile g_tx_idx = 0U;

// command code of the frame being served, so the answer can be rebuilt if asked twice
static uint8_t volatile g_cmd = 0U;

// set on CMD_PRINT: printf is not safe inside an ISR, so main prints it instead
static uint8_t volatile g_print_pending = 0U;
static char g_print_buf[I2C_FRAME_MAX];

// stand-in for a real sensor channel: counts up so a read shows the slave is alive
static uint8_t volatile g_sensor_value = 0U;

// LED state the CMD_LED_CTRL pair keeps
static uint8_t volatile g_led_state = 0U;

static I2C_Handle_t I2C1Handle;

void I2C1_EV_IRQHandler(void);
void I2C1_ER_IRQHandler(void);

/* @brief Busy-waits long enough for the button contacts to settle and the master to prepare. */
static void delay(void)
{
	for (uint32_t i = 0; i < 250000U; i++)
	{
	}
}

/* @brief Routes PB8/PB9 to I2C1 SCL/SDA, identical wiring to the master demos. */
static void i2c1_gpio_inits(void)
{
	GPIO_Handle_t I2CPins;

	I2CPins.pGPIOx = GPIOB;
	I2CPins.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_ALTFN;
	I2CPins.GPIO_PinConfig.GPIO_PinAltFunMode = 4;
	I2CPins.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_OD;
	I2CPins.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_PIN_PU;
	I2CPins.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;

	//1. scl: PB8, AF4
	I2CPins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_8;
	(void)GPIO_Init(&I2CPins);

	//2. sda: PB9, AF4
	I2CPins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_9;
	(void)GPIO_Init(&I2CPins);
}

/* @brief Drives the LED that CMD_LED_CTRL / CMD_LED_READ address. Board specific pin. */
static void slave_led_init(void)
{
	GPIO_Handle_t GpioLed;

	GpioLed.pGPIOx = GPIOA;
	GpioLed.GPIO_PinConfig.GPIO_PinNumber = I2C_SLAVE_LED_PIN;
	GpioLed.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_OUT;
	GpioLed.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;
	GpioLed.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_PP;
	GpioLed.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_NO_PUPD;

	(void)GPIO_PeriClockControl(GPIOA, ENABLE);
	(void)GPIO_Init(&GpioLed);
}

/* @brief Programs OAR1/CCR/TRISE for slave operation while PE is still cleared. */
static void i2c1_inits(void)
{
	I2C1Handle.pI2Cx = I2C1;
	I2C1Handle.I2C_Config.I2C_AckControl = I2C_ACK_ENABLE;

	// OAR1 is what makes this a slave: the address the peripheral answers on
	I2C1Handle.I2C_Config.I2C_DeviceAddress = I2C_OWN_ADDR;
	I2C1Handle.I2C_Config.I2C_FMDutyCycle = I2C_FM_DUTY_2;
	I2C1Handle.I2C_Config.I2C_SCLSpeed = I2C_SCL_SPEED_SM;

	(void)I2C_Init(&I2C1Handle);
}

/* @brief Appends one answer byte, dropping it instead of running past the frame buffer. */
static void tx_push(uint8_t byte)
{
	// A master may ask for more bytes than the command answers; the extra ones are
	// dropped rather than written past g_tx_buf
	if (g_tx_len < I2C_FRAME_MAX)
	{
		g_tx_buf[g_tx_len] = byte;
		g_tx_len++;
	}
}

/* @brief Rewinds the answer pointer so a master that repeats the read gets byte 0 again. */
static void tx_reset(void)
{
	g_tx_idx = 0U;
}

/* @brief Builds the answer frame for the request in g_rx_buf, and applies its side effects. */
static void decode_and_build_response(void)
{
	// an empty frame means the master only addressed us without writing, nothing to answer
	if (g_rx_len == 0U)
	{
		g_tx_len = 0U;
		return;
	}

	g_cmd = g_rx_buf[0];

	// the answer always starts with the ACK/NACK sentinel so the master can tell them apart
	switch (g_cmd)
	{
	case I2C_CMD_LED_CTRL:
	{
		// request is [cmd, pin, state]; the state is applied here, not when it is served
		if (g_rx_len < I2C_LEN_LED_CTRL)
		{
			tx_push(I2C_NACK);
			break;
		}

		g_led_state = g_rx_buf[2];
		GPIO_PinWrite(GPIOA, I2C_SLAVE_LED_PIN,
							 g_led_state ? GPIO_PIN_SET : GPIO_PIN_RESET);
		tx_push(I2C_ACK);
		break;
	}

	case I2C_CMD_SENSOR_READ:
	{
		// request is [cmd, pin]; the answer carries the sample behind the sentinel
		if (g_rx_len < I2C_LEN_SENSOR_READ)
		{
			tx_push(I2C_NACK);
			break;
		}

		tx_push(I2C_ACK);
		tx_push(g_sensor_value);
		break;
	}

	case I2C_CMD_LED_READ:
	{
		// request is [cmd, pin]; the answer carries the LED state behind the sentinel
		if (g_rx_len < I2C_LEN_LED_READ)
		{
			tx_push(I2C_NACK);
			break;
		}

		tx_push(I2C_ACK);
		tx_push(g_led_state);
		break;
	}

	case I2C_CMD_PRINT:
	{
		// request is [cmd, len_lo, len_hi, message...]; the length is bounds checked
		// against what actually arrived before the message is copied out
		uint32_t len;

		if (g_rx_len < I2C_LEN_PRINT_HEAD)
		{
			tx_push(I2C_NACK);
			break;
		}

		len = (uint32_t)g_rx_buf[1] | ((uint32_t)g_rx_buf[2] << 8);
		if ((len > (uint32_t)(I2C_FRAME_MAX - 1U)) ||
			(len > (uint32_t)(g_rx_len - I2C_LEN_PRINT_HEAD)))
		{
			tx_push(I2C_NACK);
			break;
		}

		// printf is not safe in ISR context, so main prints it; the buffer is NUL
		// terminated here because len is bounded by the array size minus one
		memcpy(g_print_buf, &g_rx_buf[I2C_LEN_PRINT_HEAD], len);
		g_print_buf[len] = '\0';
		g_print_pending = 1U;
		tx_push(I2C_ACK);
		break;
	}

	case I2C_CMD_ID_READ:
	{
		// request is [cmd] only; the answer is the sentinel plus a fixed identifier
		static const char id[] = "STM32F446R";

		if (g_rx_len < I2C_LEN_ID_READ)
		{
			tx_push(I2C_NACK);
			break;
		}

		tx_push(I2C_ACK);
		for (uint8_t i = 0U; i < I2C_ID_LEN; i++)
		{
			tx_push((uint8_t)id[i]);
		}
		break;
	}

	default:
	{
		// an unknown command code is refused rather than answered with garbage
		tx_push(I2C_NACK);
		break;
	}
	}
}

int main(void)
{
	//1. the LED that CMD_LED_CTRL drives; the pin is board specific
	slave_led_init();

	//2. route PB8/PB9 to I2C1 SCL/SDA
	i2c1_gpio_inits();

	//3. program OAR1/CCR/TRISE while PE is still cleared
	i2c1_inits();

	//4. enable the I2C1 event and error interrupt lines before the peripheral
	(void)NVIC_IRQInterruptConfig(IRQ_NO_I2C1_EV, ENABLE);
	(void)NVIC_IRQInterruptConfig(IRQ_NO_I2C1_ER, ENABLE);

	//5. set PE: the slave can be addressed from here on
	(void)I2C_PeripheralControl(I2C1, ENABLE);

	//6. ACK is set after PE, because the driver leaves it clear while the peripheral is off
	(void)I2C_ManageAcking(I2C1, I2C_ACK_ENABLE);

	//7. arm ITEVTEN/ITBUFEN/ITERREN so ADDR, TXE, RXNE and STOPF reach the callbacks
	(void)I2C_SlaveEnableDisableCallbackEvents(I2C1, ENABLE);

	printf("I2C1 slave ready: SM 100kHz, own address 0x%02X\n", I2C_OWN_ADDR);

	while (1)
	{
		//8. printf is not safe inside an ISR, so a deferred CMD_PRINT is served here
		if (g_print_pending)
		{
			printf("slave print: %s\n", g_print_buf);
			g_print_pending = 0U;
		}

		//9. stand-in for a sensor sample, so a read shows the slave is alive
		g_sensor_value++;
		delay();
	}

}

void I2C_ApplicationEventCallback(I2C_Handle_t *pI2CHandle, uint8_t AppEv)
{
	(void)pI2CHandle;

	switch (AppEv)
	{
	case I2C_EV_DATA_RCV:
	{
		// the master is writing: take the byte and grow the request frame
		uint8_t byte = I2C_SlaveReceiveData(I2C1);

		if (g_rx_len < I2C_FRAME_MAX)
		{
			g_rx_buf[g_rx_len] = byte;
			g_rx_len++;
		}
		break;
	}

	case I2C_EV_STOP:
	{
		// the master released the bus, so the request frame is complete: decode it and
		// build the answer, then clear the request for the next transaction
		decode_and_build_response();
		tx_reset();
		g_rx_len = 0U;
		break;
	}

	case I2C_EV_DATA_REQ:
	{
		// the master is reading: serve the next answer byte. Past the end of the frame
		// there is nothing left, so the sentinel is repeated instead of stale buffer data
		if (g_tx_idx < g_tx_len)
		{
			(void)I2C_SlaveSendData(I2C1, g_tx_buf[g_tx_idx]);
			g_tx_idx++;
		}
		else
		{
			(void)I2C_SlaveSendData(I2C1, I2C_NACK);
		}
		break;
	}

	case I2C_ERROR_AF:
	{
		// the master NACKed, which is how it ends a read. This is the normal end of a
		// slave transmission, not a fault: only rewind so a repeated read starts over
		tx_reset();
		break;
	}

	default:
	{
		// BERR, ARLO, OVR and TIMEOUT are real faults; the frame is dropped so the next
		// transaction starts from a clean request buffer
		g_rx_len = 0U;
		g_tx_len = 0U;
		tx_reset();
		break;
	}
	}
}

/* @brief I2C1 event interrupt: ADDR, TXE, RXNE and STOPF are all served by the driver. */
void I2C1_EV_IRQHandler(void)
{
	I2C_EV_IRQHandling(&I2C1Handle);
}

/* @brief I2C1 error interrupt: BERR, ARLO, AF, OVR and TIMEOUT are served by the driver. */
void I2C1_ER_IRQHandler(void)
{
	I2C_ER_IRQHandling(&I2C1Handle);
}
