/**
 * @file    08_usart.c
 * @brief   USART polled transfer example for NUCLEO-F446RE.
 * @ingroup project_nucleo_f446re_examples
 */

#include "stm32f446xx.h"
#include <stdio.h>
#include <string.h>

/*
 * USART1 blocking transmit demo. USART1 (PA9/PA10) is used instead of USART2 (PA2/PA3) because
 * on the Nucleo-F446RE those PA2/PA3 pins are hard-wired to the on-board ST-Link virtual COM
 * port: the ST-Link loads the line, so an external peer and a logic analyzer see nothing on it
 * even though the peripheral is transmitting fine. PA9/PA10 are free of that contention.
 * PA9 --> USART1_TX, PA10 --> USART1_RX (AF7, push-pull).
 * PC13 --> button on falling-edge EXTI, one press sends the next message.
 * Wiring: PA9 <-> the RX of the peer, PA10 <-> its TX, common GND.
 *
 * USART_SendData waits for TXE before each byte and for TC after the last one, so the whole frame
 * leaves the shift register before the call returns and no USART interrupt is involved. The
 * onboard button is wired through EXTI15_10, but that ISR only raises a flag; the send runs in
 * main.
 */

/*
 * @USART_MESSAGES
 * The message set one button press walks through
 */

#define MSG_COUNT		4U

// global shared variable between main code and ISR
static uint8_t volatile sButtonPressed = 0;

// debounce busy-wait: same iteration count as the 1000000/4 delay() of the other button demos
#define BUTTON_DEBOUNCE_LOOPS		250000U

// settle busy-wait after UE: one bit at 115200 is ~8.7 us, this margin lets the baud generator and
// shift register synchronize so the first frame does not leave with a malformed start bit
#define USART_UE_SETTLE_LOOPS		1000U

/* @brief Busy-waits so the button contacts settle before the press is acted on. */
static void delay(void)
{
	for (uint32_t i = 0; i < BUTTON_DEBOUNCE_LOOPS; i++)
	{
	}
}

static USART_Handle_t sUsart1Handle;

void EXTI15_10_IRQHandler(void);

/* @brief Routes PA9/PA10 to the USART1 TX/RX alternate function 7. */
static void USART1_GPIOInits(void)
{
	GPIO_Handle_t UsartPins;

	// TX: PA9, AF7. Push-pull output, no pull, so the idle line is driven high by the peripheral
	UsartPins.pGPIOx = GPIOA;
	UsartPins.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_ALTFN;
	UsartPins.GPIO_PinConfig.GPIO_PinAltFunMode = 7;
	UsartPins.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_PP;
	UsartPins.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_NO_PUPD;
	UsartPins.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;

	// TX: PA9
	UsartPins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_9;
	(void)GPIO_Init(&UsartPins);

	// RX: PA10, AF7
	UsartPins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_10;
	(void)GPIO_Init(&UsartPins);
}

/* @brief Configures USART1 for 115200 8N1 with both engines on, leaving UE clear. */
static void USART1_Inits(void)
{
	sUsart1Handle.pUSARTx = USART1;
	sUsart1Handle.USART_Config.USART_Baud = USART_STD_BAUD_115200;
	sUsart1Handle.USART_Config.USART_Mode = USART_MODE_TXRX;
	sUsart1Handle.USART_Config.USART_NoOfStopBits = USART_STOPBITS_1;
	sUsart1Handle.USART_Config.USART_WordLength = USART_WORDLEN_8BITS;
	sUsart1Handle.USART_Config.USART_ParityControl = USART_PARITY_DISABLE;
	sUsart1Handle.USART_Config.USART_HWFlowControl = USART_HW_FLOW_CTRL_NONE;

	// USART_Init programs CR1/CR2/CR3 and BRR and reports a refused baud rate; this demo has
	// nothing to fall back to, so the status is dropped on purpose
	(void)USART_Init(&sUsart1Handle);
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

/* @brief Sends one message plus its terminating CRLF over USART1 with the blocking API. */
static void usart_send_line(const char *msg)
{
	uint32_t len = (uint32_t)strlen(msg);

	// both sends wait for TXE and TC under USART_TIMEOUT_LOOPS, so a dead line reports instead
	// of hanging the demo
	if ((USART_SendData(&sUsart1Handle, (uint8_t *)(uintptr_t)msg, len) != STATUS_OK) ||
			(USART_SendData(&sUsart1Handle, (uint8_t *)"\r\n", 2U) != STATUS_OK))
	{
		printf("usart1: transmit timed out\n");
	}
}

int main(void)
{
	// the message set one press walks through, in order
	static const char *messages[MSG_COUNT] =
	{
		"Hello from STM32!",
		"USART1 blocking TX @ 115200 8N1",
		"Press the button for the next line",
		"That was the last message, wrapping around"
	};

	// index of the message the next press sends, walks the set and wraps at MSG_COUNT
	uint8_t msg_index = 0U;

	//1. the button raises EXTI15_10 on the falling edge, main only runs the send
	Button_GPIOInits();

	//2. route PA9/PA10 to USART1 TX/RX
	USART1_GPIOInits();

	//3. program CR1/CR2/CR3/BRR while UE is still clear
	USART1_Inits();

	//4. set UE: the line can be driven from here on
	(void)USART_PeripheralControl(USART1, ENABLE);

	// let the baud generator and shift register settle, so the first frame is not malformed
	for (uint32_t i = 0; i < USART_UE_SETTLE_LOOPS; i++)
	{
	}

	// boot-time one-shot on the wire (independent of the button), to prove the physical link
	usart_send_line("STM32 link test");

	printf("USART1 ready: %u 8N1, blocking TX\r\n", (unsigned int)USART_STD_BAUD_115200);

	while (1)
	{
		//5. the ISR only raises the flag, the send runs here in thread context
		if (sButtonPressed)
		{
			//6. one press sends one message, the index walks the set in order
			usart_send_line(messages[msg_index]);

			//7. advance and wrap at the end of the message set
			msg_index = (uint8_t)((msg_index + 1U) % MSG_COUNT);

			sButtonPressed = 0;

			//8. re-arm the interrupt: the ISR disables it, so one press sends one message
			(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10, ENABLE);
		}
	}

}

void EXTI15_10_IRQHandler(void)
{
	delay();	// wait until the button de-bouncing is over
	GPIO_IRQHandling(GPIO_PIN_NO_13);	// clear the pending event from the exti line
	sButtonPressed = 1;

	// disable the interrupt: main runs the send and re-arms the interrupt afterwards
	(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10, DISABLE);
}
