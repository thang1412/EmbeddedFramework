/**
 * @file    test_baseline.c
 * @brief   NUCLEO-F446RE baseline integration test for the imported driver set.
 *
 * The test runs in thread context, uses only the platform driver API, and does
 * not depend on the framework HAL (which is not implemented in M1).
 *
 * Expected board setup:
 *   PA5  LD2 green LED, push-pull output
 *   PC13 B1 user button, active-low, external pull-up on the board
 *   PA9  USART1 TX, 115200 8N1, optional USB-to-TTL
 *   PA10 USART1 RX, optional
 */

#include "stm32f446xx.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EXPECTED_SYSCLK_HZ       16000000UL
#define EXPECTED_HCLK_HZ         16000000UL
#define EXPECTED_VERSION         ((1UL << 16) | (0UL << 8) | 0UL)
#define BUTTON_TIMEOUT_MS        10000UL
#define BUTTON_STABLE_SAMPLES    3U
#define BUTTON_SAMPLE_MS         20UL
#define LED_PASS_HALF_MS         500UL
#define LED_FAIL_HALF_MS         100UL
#define LED_PROMPT_HALF_MS       250UL
#define UART_BAUD                115200UL

typedef struct
{
    USART_Handle_t uart;
    uint32_t failures;
    bool uart_ok;
    bool systick_ok;
    uint16_t reserved;
} TestContext_t;

static void busy_delay_ms(uint32_t ms)
{
    volatile uint32_t loops = ms * 4000UL;

    while (loops > 0UL)
    {
        loops--;
    }
}

static void delay_ms(TestContext_t *ctx, uint32_t ms)
{
    if (ctx->systick_ok)
    {
        SysTick_DelayMs(ms);
    }
    else
    {
        busy_delay_ms(ms);
    }
}

static void send_char(TestContext_t *ctx, char ch)
{
    uint8_t byte = (uint8_t)ch;

    if (!ctx->uart_ok)
    {
        return;
    }

    if (USART_SendData(&ctx->uart, &byte, 1U) != STATUS_OK)
    {
        ctx->uart_ok = false;
    }
}

static void send_text(TestContext_t *ctx, const char *text)
{
    while ((text != NULL) && (*text != '\0'))
    {
        send_char(ctx, *text);
        text++;
    }
}

static void send_line(TestContext_t *ctx, const char *text)
{
    send_text(ctx, text);
    send_char(ctx, '\r');
    send_char(ctx, '\n');
}

static void record_result(TestContext_t *ctx, const char *id, bool passed,
                          const char *detail)
{
    if (!passed)
    {
        ctx->failures++;
    }

    send_text(ctx, id);
    send_text(ctx, passed ? ": PASS " : ": FAIL ");
    send_line(ctx, detail);
}

static bool uart_init(TestContext_t *ctx)
{
    GPIO_Handle_t pins = {0};

    pins.pGPIOx = GPIOA;
    pins.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_ALTFN;
    pins.GPIO_PinConfig.GPIO_PinAltFunMode = 7U;
    pins.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_PP;
    pins.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_NO_PUPD;
    pins.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;

    pins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_9;
    if (GPIO_Init(&pins) != STATUS_OK)
    {
        return false;
    }

    pins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_10;
    if (GPIO_Init(&pins) != STATUS_OK)
    {
        return false;
    }

    ctx->uart.pUSARTx = USART1;
    ctx->uart.USART_Config.USART_Baud = UART_BAUD;
    ctx->uart.USART_Config.USART_Mode = USART_MODE_TXRX;
    ctx->uart.USART_Config.USART_NoOfStopBits = USART_STOPBITS_1;
    ctx->uart.USART_Config.USART_WordLength = USART_WORDLEN_8BITS;
    ctx->uart.USART_Config.USART_ParityControl = USART_PARITY_DISABLE;
    ctx->uart.USART_Config.USART_HWFlowControl = USART_HW_FLOW_CTRL_NONE;

    if (USART_Init(&ctx->uart) != STATUS_OK)
    {
        return false;
    }

    if (USART_PeripheralControl(USART1, ENABLE) != STATUS_OK)
    {
        return false;
    }

    for (volatile uint32_t settle = 0U; settle < 1000U; settle++)
    {
        /* Let the baud generator and shift register settle. */
    }

    return true;
}

static bool led_init(void)
{
    GPIO_Handle_t led = {0};

    led.pGPIOx = GPIOA;
    led.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_5;
    led.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_OUT;
    led.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;
    led.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_PP;
    led.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_NO_PUPD;

    return GPIO_Init(&led) == STATUS_OK;
}

static bool button_init(void)
{
    GPIO_Handle_t button = {0};

    button.pGPIOx = GPIOC;
    button.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_13;
    button.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_IN;
    button.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;
    button.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_PIN_PU;

    return GPIO_Init(&button) == STATUS_OK;
}

static bool wait_for_button(TestContext_t *ctx, uint8_t expected, uint32_t timeout_ms)
{
    uint32_t elapsed_ms = 0U;
    uint8_t stable = 0U;

    while (elapsed_ms < timeout_ms)
    {
        if (GPIO_PinRead(GPIOC, GPIO_PIN_NO_13) == expected)
        {
            stable++;
            if (stable >= BUTTON_STABLE_SAMPLES)
            {
                return true;
            }
        }
        else
        {
            stable = 0U;
        }

        delay_ms(ctx, BUTTON_SAMPLE_MS);
        elapsed_ms += BUTTON_SAMPLE_MS;
    }

    return false;
}

static bool wait_for_press(TestContext_t *ctx, uint32_t timeout_ms)
{
    uint32_t elapsed_ms = 0U;
    uint32_t led_elapsed_ms = 0U;
    uint8_t stable = 0U;

    while (elapsed_ms < timeout_ms)
    {
        if (GPIO_PinRead(GPIOC, GPIO_PIN_NO_13) == GPIO_PIN_RESET)
        {
            stable++;
            if (stable >= BUTTON_STABLE_SAMPLES)
            {
                return true;
            }
        }
        else
        {
            stable = 0U;
        }

        led_elapsed_ms += BUTTON_SAMPLE_MS;
        if (led_elapsed_ms >= LED_PROMPT_HALF_MS)
        {
            (void)GPIO_PinToggle(GPIOA, GPIO_PIN_NO_5);
            led_elapsed_ms = 0U;
        }

        delay_ms(ctx, BUTTON_SAMPLE_MS);
        elapsed_ms += BUTTON_SAMPLE_MS;
    }

    return false;
}

_Noreturn static void indicate_pass(void)
{
    while (true)
    {
        (void)GPIO_PinToggle(GPIOA, GPIO_PIN_NO_5);
        busy_delay_ms(LED_PASS_HALF_MS);
    }
}

_Noreturn static void indicate_fail(void)
{
    while (true)
    {
        (void)GPIO_PinToggle(GPIOA, GPIO_PIN_NO_5);
        busy_delay_ms(LED_FAIL_HALF_MS);
    }
}

int main(void)
{
    TestContext_t ctx = {0};
    uint32_t sysclk;
    uint32_t hclk;
    uint32_t version;
    Status_t status;
    bool button_ok;

    ctx.uart_ok = uart_init(&ctx);

    if (!led_init())
    {
        /* Without the LED the test cannot report a result. */
        return 0;
    }

    send_line(&ctx, "NUCLEO-F446RE baseline test");

    version = Driver_GetVersion();
    record_result(&ctx, "T1", version == EXPECTED_VERSION, "driver version 1.0.0");

    sysclk = RCC_GetSYSCLKValue();
    hclk = RCC_GetHCLKValue();
    record_result(&ctx, "T3",
                  (sysclk == EXPECTED_SYSCLK_HZ) && (hclk == EXPECTED_HCLK_HZ),
                  "SYSCLK/HCLK 16 MHz HSI, PLL off");

    ctx.systick_ok = (hclk > 0U) &&
                     (SysTick_Init((hclk / 1000U) - 1U) == STATUS_OK);
    if (ctx.systick_ok)
    {
        SysTick_DelayMs(10U);
        SysTick_DelayUs(100U);
    }
    record_result(&ctx, "T2", ctx.systick_ok, "SysTick delay completed");

    button_ok = button_init();
    if (!button_ok)
    {
        record_result(&ctx, "T5", false, "button GPIO initialization failed");
    }

    status = STATUS_OK;
    for (uint32_t toggle = 0U; toggle < 4U; toggle++)
    {
        status = GPIO_PinToggle(GPIOA, GPIO_PIN_NO_5);
        if (status != STATUS_OK)
        {
            break;
        }
        delay_ms(&ctx, LED_PASS_HALF_MS);
    }
    record_result(&ctx, "T4", status == STATUS_OK, "PA5 toggled every 500 ms");

    if (button_ok)
    {
        send_line(&ctx, "T5: press B1 (PC13) within 10 s; LED blinks at 2 Hz");
        if (!wait_for_press(&ctx, BUTTON_TIMEOUT_MS))
        {
            record_result(&ctx, "T5", false, "button press timeout");
        }
        else
        {
            (void)GPIO_PinWrite(GPIOA, GPIO_PIN_NO_5, GPIO_PIN_SET);
            if (!wait_for_button(&ctx, GPIO_PIN_SET, BUTTON_TIMEOUT_MS))
            {
                record_result(&ctx, "T5", false, "button release timeout");
            }
            else
            {
                record_result(&ctx, "T5", true, "released 1, pressed 0, released 1");
            }
            (void)GPIO_PinWrite(GPIOA, GPIO_PIN_NO_5, GPIO_PIN_RESET);
        }
    }

    if (ctx.uart_ok)
    {
        send_line(&ctx, "T6: INFO USART1 115200 8N1 output emitted");
    }

    if (ctx.failures == 0U)
    {
        send_line(&ctx, "RESULT: PASS");
        indicate_pass();
    }
    else
    {
        send_line(&ctx, "RESULT: FAIL");
        indicate_fail();
    }
}
