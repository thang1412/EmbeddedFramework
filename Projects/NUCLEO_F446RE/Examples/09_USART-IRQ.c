/**
 * @file    09_USART-IRQ.c
 * @brief   USART interrupt-driven transfer example for NUCLEO-F446RE.
 * @ingroup project_nucleo_f446re_examples
 */

#include "stm32f446xx.h"
#include <stdio.h>
#include <string.h>

/*
 * USART1 interrupt-driven full-duplex demo on the virtual COM port.
 * PA9 --> USART1_TX, PA10 --> USART1_RX (AF7, push-pull).
 * Wiring: PA9 <-> the RX of the USB-serial adapter, PA10 <-> its TX, common GND.
 *
 * A 1 Hz SysTick raises a beacon request, but the transmit itself never runs in the tick: it only
 * queues a beacon line with USART_SendDataIT, and the USART1_IRQHandler moves the bytes to DR one
 * TXE at a time while USART_ApplicationEventCallback reports the end so the next beacon can be
 * queued. The receive path is interrupt-driven too: a byte that arrives raises RXNE, the ISR
 * stores it, and main echoes it back once the callback reports the byte is ready. No DR access and
 * no printf happens in the ISR.
 */

/*
 * @SYSTICK_TICK_HZ
 * How often the beacon is queued, in ticks per second. The SysTick clock is the 16 MHz HSI, so
 * the reload value is derived from it
 */

#define SYSTICK_CLK_HZ		16000000U
#define SYSTICK_TICK_HZ		1U

/*
 * @UPTIME_STATE
 * An uptime counter the beacon prints: the tick ISR bumps the seconds and main formats them as
 * a dd:hh:mm:ss string
 */

#define SECONDS_PER_DAY			86400U
#define SECONDS_PER_HOUR		3600U
#define SECONDS_PER_MINUTE		60U

/*
 * @UPTIME_STR_MAX
 * Buffer size for the dd:hh:mm:ss uptime string: up to 5 day digits, three 2-digit fields, three
 * separators and the terminator
 */

#define UPTIME_STR_MAX		16U

// global shared variables between main code and the USART callbacks (ISR context)
static USART_Handle_t USART1Handle;
static uint32_t volatile g_uptime_seconds = 0;
static uint8_t volatile g_beacon_due = 0;
static uint8_t volatile g_rx_byte_ready = 0;
static uint8_t g_rx_byte = 0;

// the byte echoed back over TX. Separate from g_rx_byte on purpose: g_rx_byte is re-armed as the
// receive destination as soon as a byte is taken, so the in-flight echo needs its own storage that
// the next receive cannot overwrite
static uint8_t g_echo_byte = 0;

void USART1_IRQHandler(void);
void SysTick_Handler(void);

/* @brief Arms SysTick to interrupt at SYSTICK_TICK_HZ from the HSI processor clock. */
static void uptime_systick_init(void)
{
	// reload so the counter wraps SYSTICK_TICK_HZ times per second: clock / tick rate, minus the
	// terminal count the hardware counts down through
	uint32_t reload = (SYSTICK_CLK_HZ / SYSTICK_TICK_HZ) - 1U;

	// clear the reload register, then load the computed value
	*SYSTICK_LOAD = reload;

	// CLKSOURCE = processor clock, TICKINT = SysTick exception request, ENABLE = counter on
	*SYSTICK_CTRL = (1U << SYSTICK_CTRL_CLKSOURCE) |
		(1U << SYSTICK_CTRL_TICKINT) | (1U << SYSTICK_CTRL_ENABLE);
}

/* @brief Formats a second count as dd:hh:mm:ss into buf, which must hold UPTIME_STR_MAX bytes. */
static void seconds_to_string(uint32_t total, char *buf)
{
	uint32_t days = total / SECONDS_PER_DAY;
	uint32_t hours = (total % SECONDS_PER_DAY) / SECONDS_PER_HOUR;
	uint32_t minutes = (total % SECONDS_PER_HOUR) / SECONDS_PER_MINUTE;
	uint32_t seconds = total % SECONDS_PER_MINUTE;

	// dd:hh:mm:ss plus the terminator, zero padded so the width never changes. A uint32_t uptime
	// reaches 5 day digits, so the fields together need 14 characters plus the terminator
	(void)snprintf(buf, UPTIME_STR_MAX, "%02lu:%02lu:%02lu:%02lu",
			(unsigned long)days, (unsigned long)hours,
			(unsigned long)minutes, (unsigned long)seconds);
}

/* @brief Routes PA9/PA10 to the USART1 TX/RX alternate function 7. */
static void USART1_GPIOInits(void)
{
	GPIO_Handle_t UsartPins;

	UsartPins.pGPIOx = GPIOA;
	UsartPins.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_ALTFN;
	UsartPins.GPIO_PinConfig.GPIO_PinAltFunMode = 7;
	UsartPins.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_PP;
	UsartPins.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_NO_PUPD;
	UsartPins.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;

	// TX: PA9
	UsartPins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_9;
	(void)GPIO_Init(&UsartPins);

	// RX: PA10
	UsartPins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_10;
	(void)GPIO_Init(&UsartPins);
}

/* @brief Configures USART1 for 115200 8N1 with both engines on, leaving UE clear. */
static void USART1_Inits(void)
{
	USART1Handle.pUSARTx = USART1;
	USART1Handle.USART_Config.USART_Baud = USART_STD_BAUD_115200;
	USART1Handle.USART_Config.USART_Mode = USART_MODE_TXRX;
	USART1Handle.USART_Config.USART_NoOfStopBits = USART_STOPBITS_1;
	USART1Handle.USART_Config.USART_WordLength = USART_WORDLEN_8BITS;
	USART1Handle.USART_Config.USART_ParityControl = USART_PARITY_DISABLE;
	USART1Handle.USART_Config.USART_HWFlowControl = USART_HW_FLOW_CTRL_NONE;

	// the demo has no recovery path for a refused baud rate, so the status is dropped on
	// purpose
	(void)USART_Init(&USART1Handle);
}

/* @brief Enables the USART1 interrupt line in the NVIC at the highest urgency. */
static void USART1_IRQConfig(void)
{
	(void)NVIC_IRQPriorityConfig(IRQ_NO_USART1, NVIC_IRQ_PRI0);
	(void)NVIC_IRQInterruptConfig(IRQ_NO_USART1, ENABLE);
}

/* @brief Queues a beacon line with USART_SendDataIT; the ISR moves the bytes, the caller blocks. */
static void queue_beacon(const char *line)
{
	// keep asking until the driver accepts the start, in case a transfer just closed
	while (USART_SendDataIT(&USART1Handle, (uint8_t *)(uintptr_t)line, (uint32_t)strlen(line)) != USART_READY)
	{
	}
}

int main(void)
{
	// scratch for the beacon line, built fresh each tick from the uptime counter
	static char beacon[UPTIME_STR_MAX + 16U];

	//1. route PA9/PA10 to USART1 TX/RX
	USART1_GPIOInits();

	//2. program CR1/CR2/CR3/BRR while UE is still clear
	USART1_Inits();

	//3. enable the USART1 interrupt line before the peripheral starts raising it
	USART1_IRQConfig();

	//4. arm the 1 Hz uptime tick
	uptime_systick_init();

	//5. set UE: TX and RX engines run from here on
	(void)USART_PeripheralControl(USART1, ENABLE);

	//6. arm the first receive, the later ones are re-armed in the loop after each byte
	USART_ReceiveDataIT(&USART1Handle, &g_rx_byte, 1U);

	printf("USART1 ready: %u 8N1, interrupt driven\r\n", (unsigned int)USART_STD_BAUD_115200);

	while (1)
	{
		//7. the 1 Hz tick asked for a beacon: build the line and queue it for interrupt transmit
		if (g_beacon_due != 0U)
		{
			char uptime[UPTIME_STR_MAX];
			g_beacon_due = 0U;

			seconds_to_string(g_uptime_seconds, uptime);
			(void)snprintf(beacon, sizeof(beacon), "uptime %s\r\n", uptime);
			queue_beacon(beacon);
		}

		//8. the RX ISR stored one byte: copy it, echo it back, then re-arm the receiver so the next
		// byte raises another RXNE and is not lost to an overrun
		if (g_rx_byte_ready != 0U)
		{
			g_rx_byte_ready = 0U;
			g_echo_byte = g_rx_byte;

			// re-arm the receive first, so it runs while the echo is being shifted out
			USART_ReceiveDataIT(&USART1Handle, &g_rx_byte, 1U);

			// keep asking until the driver accepts the echo, in case a beacon is still in flight
			while (USART_SendDataIT(&USART1Handle, &g_echo_byte, 1U) != USART_READY)
			{
			}
		}
	}

}

void USART1_IRQHandler(void)
{
	USART_IRQHandling(&USART1Handle);
}

void USART_ApplicationEventCallback(USART_Handle_t *pUSARTHandle, uint8_t AppEv)
{
	(void)pUSARTHandle;

	if (AppEv == USART_EVENT_TX_CMPLT)
	{
		// a queued frame finished; nothing to do, the next queue retries until it is accepted
	}
	else if (AppEv == USART_EVENT_RX_CMPLT)
	{
		// one byte finished: main picks it up and echoes it in thread context
		g_rx_byte_ready = 1U;
	}
	else if (AppEv == USART_ERR_ORE)
	{
		// a byte was overwritten before it was read, so it was dropped; nothing to echo
	}
}

void SysTick_Handler(void)
{
	g_uptime_seconds++;

	// ask main to queue a beacon; the print itself does not run here, only the request is raised
	g_beacon_due = 1U;
}
