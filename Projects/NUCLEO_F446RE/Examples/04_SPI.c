/**
 * @file    04_spi.c
 * @brief   SPI transfer example for NUCLEO-F446RE.
 * @ingroup project_nucleo_f446re_examples
 */

#include "stm32f446xx.h"
#include <stdio.h>
#include <string.h>

/*
 * PB14 --> SPI2_MISO
 * PB15 --> SPI2_MOSI
 * PB13 -> SPI2_SCLK
 * PB12 --> GPIO output, software CS to the slave (active low)
 * PC13 --> GPIO input, onboard user button: pulled up, the press edge is the falling one and is
 *          routed to EXTI line 13 (EXTI15_10 IRQ)
 * ALT function mode : 5 on SCLK, MOSI and MISO
 *
 * The master speaks the command protocol of the ESP32 slave in ESP32/SPI/main/main.c. One command
 * is two CS-bounded full-duplex frames: a request frame (command code + arguments) and a response
 * frame (the ACK/NACK byte, then the data of a read command). CS is pulsed per frame because the
 * ESP32 slave stages its answer between them. The bus is driven through the stm32f446xx_spi_driver
 * API (SPI_SendData / SPI_ReceiveData), DR is never touched directly, and the clock is slow on
 * purpose because the slave shifts the bus in software. SPI_LINK_STAGE selects how far it runs.
 */

/*
 * @SPI_PROTOCOL
 * Command codes and response bytes of the slave protocol
 */

#define SPI_CMD_LED_CTRL		0x50U
#define SPI_CMD_SENSOR_READ		0x51U
#define SPI_CMD_LED_READ		0x52U
#define SPI_CMD_PRINT			0x53U
#define SPI_CMD_ID_READ			0x54U
#define SPI_ACK					0xF5U
#define SPI_NACK				0xA5U
#define SPI_FRAME_MAX			32U
#define SPI_LED_PIN				9
#define SPI_ID_LEN				10U
#define SPI_CMD_COUNT			5U

/*
 * @SPI_LINK_STAGE
 * 1: transmit the request frame only, no response frame is clocked (stage 1: verify the MOSI
 *    path against the slave's receive-only build)
 * 2: the full two-frame command protocol. The slave carries the same switch, SLAVE_LINK_STAGE in
 *    ESP32/SPI/main/main.c, and the two are set together
 */
#define SPI_LINK_STAGE		2

// global shared variable between main code and ISR
static uint8_t volatile sButtonPressed = 0;

// debounce busy-wait: same iteration count as the 1000000/4 delay() of the other button demos
#define BUTTON_DEBOUNCE_LOOPS		250000U

/* @brief Busy-waits so the button contacts settle and the slave can re-arm its next frame. */
static void delay(void)
{
	for (uint32_t i = 0; i < BUTTON_DEBOUNCE_LOOPS; i++)
	{
	}
}

void EXTI15_10_IRQHandler(void);

static void spi2_gpio_inits(void)
{
	GPIO_Handle_t spi_pins;

	spi_pins.gpio_port = GPIOB;
	spi_pins.pin_config.mode = GPIO_MODE_ALTFN;
	spi_pins.pin_config.alternate_function = 5;
	spi_pins.pin_config.output_type = GPIO_OP_TYPE_PP;
	spi_pins.pin_config.pull = GPIO_NO_PUPD;
	spi_pins.pin_config.speed = GPIO_SPEED_FAST;

	// SCLK
	spi_pins.pin_config.pin_number = GPIO_PIN_NO_13;
	(void)GPIO_Init(&spi_pins);

	// MOSI
	spi_pins.pin_config.pin_number = GPIO_PIN_NO_15;
	(void)GPIO_Init(&spi_pins);

	// MISO
	spi_pins.pin_config.pin_number = GPIO_PIN_NO_14;
	(void)GPIO_Init(&spi_pins);

	// CS: PB12 is driven as a plain GPIO output and not as the SPI2_NSS alternate function, so
	// the application can pulse it around each frame
	spi_pins.pin_config.pin_number = GPIO_PIN_NO_12;
	spi_pins.pin_config.mode = GPIO_MODE_OUT;
	(void)GPIO_Init(&spi_pins);
}

static void spi2_inits(void)
{
	SPI_Handle_t spi2_handle;

	spi2_handle.spi_regs = SPI2;
	spi2_handle.config.bus_config = SPI_BUS_CONFIG_FD;
	spi2_handle.config.device_mode = SPI_DEVICE_MODE_MASTER;
	// the ESP32 slave shifts the bus in software and its latency is about half a bit at the
	// fastest the bus would allow, so the clock is left slow enough for it to keep up
	spi2_handle.config.sclk_speed = SPI_SCLK_SPEED_DIV16;
	spi2_handle.config.data_frame_format = SPI_DFF_8BITS;
	spi2_handle.config.clock_polarity = SPI_CPOL_HIGH;
	spi2_handle.config.clock_phase = SPI_CPHA_LOW;
	spi2_handle.config.software_slave_management = SPI_SSM_EN;	// software slave management enabled for NSS pin

	// SPI_Init drains a frame that is still on the wire and reports a bus that never releases
	// BSY; this demo has no recovery path, so the status is dropped on purpose
	(void)SPI_Init(&spi2_handle);
}

static void button_gpio_inits(void)
{
	GPIO_Handle_t button_gpio;

	// the onboard button on PC13 is the send signal: pulled up, so the press is a falling edge
	button_gpio.gpio_port = GPIOC;
	button_gpio.pin_config.pin_number = GPIO_PIN_NO_13;
	button_gpio.pin_config.mode = GPIO_MODE_IT_FT;
	button_gpio.pin_config.speed = GPIO_SPEED_FAST;
	button_gpio.pin_config.pull = GPIO_PIN_PU;

	(void)GPIO_Init(&button_gpio);

	// GPIO_Init maps PC13 onto EXTI line 13, so the falling edge raises the EXTI15_10 IRQ
	(void)NVIC_IRQPriorityConfig(IRQ_NO_EXTI15_10,NVIC_IRQ_PRI15);
	(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10,ENABLE);
}

/* @brief Full-duplex 8-bit exchange: clocks one byte out on MOSI and one in on MISO per step. */
static Status_t spi2_transfer(const uint8_t *tx_buffer, uint8_t *rx_buffer, uint32_t len)
{
	for (uint32_t i = 0U; i < len; i++)
	{
		uint8_t txbyte = tx_buffer[i];

		// the driver does the flag handshake: SPI_SendData waits for TXE and stores the byte,
		// SPI_ReceiveData waits for RXNE and takes the byte the slave put on MISO meanwhile.
		// Both waits spend the driver's poll budget, so a dead bus reports instead of hanging
		if ((SPI_SendData(SPI2, &txbyte, 1U) != STATUS_OK) ||
				(SPI_ReceiveData(SPI2, &rx_buffer[i], 1U) != STATUS_OK))
		{
			return STATUS_ERROR;
		}
	}

	return STATUS_OK;
}

/* @brief One CS-bounded frame: select the slave, exchange len bytes, release, let it re-arm. */
static Status_t spi2_frame(const uint8_t *tx_buffer, uint8_t *rx_buffer, uint32_t len)
{
	Status_t ret;

	//1. CS low selects the slave for this frame
	(void)GPIO_PinWrite(GPIOB,GPIO_PIN_NO_12,GPIO_PIN_RESET);

	//2. clock the frame in both directions
	ret = spi2_transfer(tx_buffer, rx_buffer, len);

	//3. wait for the last bit to leave the shift register, BUSY is set for the transfer; the
	// budget is the driver's, so a slave that holds the bus cannot hang the demo
	if (WaitForFlagReset(&SPI2->SR, SPI_BUSY_FLAG, SPI_TIMEOUT_LOOPS) != STATUS_OK)
	{
		ret = STATUS_ERROR;
	}

	//4. CS high releases the slave; its driver closes the frame on this edge
	(void)GPIO_PinWrite(GPIOB,GPIO_PIN_NO_12,GPIO_PIN_SET);

	//5. give the slave time to parse the frame and arm the next one
	delay();

	return ret;
}

/* @brief Reports whether the response byte is the ACK of the slave protocol. */
static uint8_t spi2_verify_response(uint8_t ackbyte)
{
	if (ackbyte == SPI_ACK)
	{
		return 1U;
	}

	return 0U;
}

/* @brief Sends the request frame, reads the response frame and reports the ACK/NACK byte. */
static uint8_t spi2_command(const uint8_t *request, uint32_t request_len, uint8_t *response, uint32_t response_len)
{
	uint8_t dummy[SPI_FRAME_MAX];

	// reject a frame that does not fit the scratch buffer, or one with no response byte to report
	if ((request_len == 0U) || (request_len > SPI_FRAME_MAX) || (response_len == 0U) || (response_len > SPI_FRAME_MAX))
	{
		return SPI_NACK;
	}

	//1. request frame: the slave only listens, the bytes it echoes back are discarded
	if (spi2_frame(request, dummy, request_len) != STATUS_OK)
	{
		printf("request frame timed out\n");
		return SPI_NACK;
	}

#if SPI_LINK_STAGE < 2
	// stage 1: only the request frame is clocked, so there is no response to read back
	(void)response;
	return SPI_NACK;
#else
	//2. response frame: dummy 0xFF bytes clock the slave's ACK/NACK and its data out
	memset(dummy, 0xFFU, response_len);
	if (spi2_frame(dummy, response, response_len) != STATUS_OK)
	{
		printf("response frame timed out\n");
		return SPI_NACK;
	}

	//3. dump the raw bytes of the answer, then report what the first one is
	printf("response(%u):", (unsigned)response_len);
	for (uint32_t i = 0U; i < response_len; i++)
	{
		printf(" %02X", (unsigned)response[i]);
	}

	if (response[0] == SPI_ACK)
	{
		printf(" ACK\n");
	}
	else if (response[0] == SPI_NACK)
	{
		printf(" NACK\n");
	}
	else
	{
		printf(" unexpected\n");
	}

	return response[0];
#endif
}

/* @brief CMD_LED_CTRL: command code, pin number and the on value. */
static void spi2_cmd_led_ctrl(void)
{
	uint8_t request[3];
	uint8_t response[1];

	request[0] = SPI_CMD_LED_CTRL;
	request[1] = SPI_LED_PIN;
	request[2] = 1;

	(void)spi2_command(request, 3U, response, 1U);
}

/* @brief CMD_SENSOR_READ: command code and the analog pin number. */
static void spi2_cmd_sensor_read(void)
{
	uint8_t request[2];
	uint8_t response[2];

	request[0] = SPI_CMD_SENSOR_READ;
	request[1] = 0;

	if (spi2_verify_response(spi2_command(request, 2U, response, 2U)))
	{
		printf("sensor value: %d\n", response[1]);
	}
}

/* @brief CMD_LED_READ: command code and the pin number, the state comes back in the response. */
static void spi2_cmd_led_read(void)
{
	uint8_t request[2];
	uint8_t response[2];

	request[0] = SPI_CMD_LED_READ;
	request[1] = SPI_LED_PIN;

	if (spi2_verify_response(spi2_command(request, 2U, response, 2U)))
	{
		printf("led state: %d\n", response[1]);
	}
}

/* @brief CMD_PRINT: command code, a little-endian 16-bit length and the message bytes. */
static void spi2_cmd_print(void)
{
	static const char message[] = "Hello slave!";
	uint8_t request[SPI_FRAME_MAX];
	uint8_t response[1];
	uint32_t len = (uint32_t)(sizeof(message) - 1U);

	request[0] = SPI_CMD_PRINT;
	request[1] = (uint8_t)len;
	request[2] = (uint8_t)(len >> 8);
	memcpy(&request[3], message, len);

	(void)spi2_command(request, 3U + len, response, 1U);
}

/* @brief CMD_ID_READ: no argument, the 10-byte slave identifier comes back in the response. */
static void spi2_cmd_id_read(void)
{
	uint8_t request[1];
	uint8_t response[1 + SPI_ID_LEN];

	request[0] = SPI_CMD_ID_READ;

	if (spi2_verify_response(spi2_command(request, 1U, response, 1U + SPI_ID_LEN)))
	{
		printf("slave id: %.*s\n", (int)SPI_ID_LEN, (const char *)&response[1]);
	}
}

int main(void)
{
	// index of the command the next press runs, walks the set and wraps at SPI_CMD_COUNT
	uint8_t command_index = 0U;

	// initialize the button peripheral parameters
	button_gpio_inits();

	// initialize the GPIO pins SPI2 is routed to
	spi2_gpio_inits();

	// CS idles high: GPIO_Init leaves ODR at 0, that is a selected slave from the first clock
	(void)GPIO_PinWrite(GPIOB,GPIO_PIN_NO_12,GPIO_PIN_SET);

	// initialize the SPI2 peripheral parameters
	spi2_inits();

	// SSM = 1 with SSI = 1 holds the internal NSS high: PB12 no longer feeds SPI2_NSS, and a low
	// internal NSS in master mode raises MODF, which clears SPE
	(void)SPI_SlaveSelect(SPI2,ENABLE);

	// enable the SPI2 peripheral
	(void)SPI_PeripheralControl(SPI2,ENABLE);

	printf("SPI2 master ready: mode 2 (CPOL=1, CPHA=0)\n");

	while(1)
	{
		//1. the ISR only raises the flag, the command exchange runs here in the thread context
		if(sButtonPressed)
		{
			//2. one press runs one command, the index walks the set in order
			switch (command_index)
			{
				case 0:
					spi2_cmd_led_ctrl();
					break;
				case 1:
					spi2_cmd_sensor_read();
					break;
				case 2:
					spi2_cmd_led_read();
					break;
				case 3:
					spi2_cmd_print();
					break;
				case 4:
					spi2_cmd_id_read();
					break;
				default:
					break;
			}

			//3. advance and wrap at the end of the command set
			command_index = (uint8_t)((command_index + 1U) % SPI_CMD_COUNT);

			sButtonPressed = 0;

			//4. re-arm the interrupt: the ISR disables it, so one press runs one command
			(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10,ENABLE);
		}
	}

}

void EXTI15_10_IRQHandler(void)
{
	delay();	// wait until the button de-bouncing is over
	GPIO_IRQHandling(GPIO_PIN_NO_13);	// clear the pending event from the exti line
	sButtonPressed = 1;

	// disable the interrupt: main runs the exchange and re-arms the interrupt afterwards
	(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10,DISABLE);
}
