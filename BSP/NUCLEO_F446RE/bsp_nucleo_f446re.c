/**
 * @file    bsp_nucleo_f446re.c
 * @brief   NUCLEO-F446RE board clock configuration and GPIO pin map.
 * @ingroup bsp_nucleo_f446re
 */

#include "bsp_nucleo_f446re.h"

#include <stdbool.h>

static const STM32F4_ClockConfig_t sBspClockConfig =
{
	.hse_hz = BSP_NUCLEO_F446RE_HSE_HZ,
	.pll_m = BSP_NUCLEO_F446RE_PLL_M,
	.pll_n = BSP_NUCLEO_F446RE_PLL_N,
	.pll_p = BSP_NUCLEO_F446RE_PLL_P,
	.pll_q = BSP_NUCLEO_F446RE_PLL_Q,
	.ahb_div = BSP_NUCLEO_F446RE_AHB_DIV,
	.apb1_div = BSP_NUCLEO_F446RE_APB1_DIV,
	.apb2_div = BSP_NUCLEO_F446RE_APB2_DIV,
	.flash_latency = BSP_NUCLEO_F446RE_FLASH_LATENCY,
	.hse_bypass = true,
	.reserved = { 0U, 0U, 0U },
};

const STM32F4_ClockConfig_t *BSP_NUCLEO_F446RE_GetClockConfig(void)
{
	return &sBspClockConfig;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_LED_LD2_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_LED_LD2_PORT,
			 BSP_NUCLEO_F446RE_LED_LD2_PIN };
	return pin;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_BUTTON_B1_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_BUTTON_B1_PORT,
			 BSP_NUCLEO_F446RE_BUTTON_B1_PIN };
	return pin;
}

HAL_GPIO_State_t BSP_NUCLEO_F446RE_BUTTON_B1_ActiveState(void)
{
	return BSP_NUCLEO_F446RE_BUTTON_B1_ACTIVE;
}

uint32_t BSP_NUCLEO_F446RE_BUTTON_DebounceMs(void)
{
	return BSP_NUCLEO_F446RE_BUTTON_DEBOUNCE_MS;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_UART2_TX_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_UART2_TX_PORT,
				 BSP_NUCLEO_F446RE_UART2_TX_PIN };
	return pin;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_UART2_RX_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_UART2_RX_PORT,
				 BSP_NUCLEO_F446RE_UART2_RX_PIN };
	return pin;
}

uint8_t BSP_NUCLEO_F446RE_UART2_AlternateFunction(void)
{
	return BSP_NUCLEO_F446RE_UART2_AF;
}

STM32F4_UART_Instance_t BSP_NUCLEO_F446RE_UART2_Instance(void)
{
	return STM32F4_UART_INSTANCE_USART2;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_UART1_TX_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_UART1_TX_PORT,
				 BSP_NUCLEO_F446RE_UART1_TX_PIN };
	return pin;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_UART1_RX_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_UART1_RX_PORT,
				 BSP_NUCLEO_F446RE_UART1_RX_PIN };
	return pin;
}

uint8_t BSP_NUCLEO_F446RE_UART1_AlternateFunction(void)
{
	return BSP_NUCLEO_F446RE_UART1_AF;
}

STM32F4_UART_Instance_t BSP_NUCLEO_F446RE_UART1_Instance(void)
{
	return STM32F4_UART_INSTANCE_USART1;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI2_SCK_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_SPI2_SCK_PORT,
				 BSP_NUCLEO_F446RE_SPI2_SCK_PIN };
	return pin;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI2_MISO_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_SPI2_MISO_PORT,
				 BSP_NUCLEO_F446RE_SPI2_MISO_PIN };
	return pin;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI2_MOSI_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_SPI2_MOSI_PORT,
				 BSP_NUCLEO_F446RE_SPI2_MOSI_PIN };
	return pin;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI2_CS_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_SPI2_CS_PORT,
				 BSP_NUCLEO_F446RE_SPI2_CS_PIN };
	return pin;
}

uint8_t BSP_NUCLEO_F446RE_SPI2_AlternateFunction(void)
{
	return BSP_NUCLEO_F446RE_SPI2_AF;
}

STM32F4_SPI_Instance_t BSP_NUCLEO_F446RE_SPI2_Instance(void)
{
	return STM32F4_SPI_INSTANCE_SPI2;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI1_SCK_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_SPI1_SCK_PORT,
				 BSP_NUCLEO_F446RE_SPI1_SCK_PIN };
	return pin;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI1_MISO_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_SPI1_MISO_PORT,
				 BSP_NUCLEO_F446RE_SPI1_MISO_PIN };
	return pin;
}

HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI1_MOSI_Pin(void)
{
	HAL_GPIO_Pin_t pin = { BSP_NUCLEO_F446RE_SPI1_MOSI_PORT,
				 BSP_NUCLEO_F446RE_SPI1_MOSI_PIN };
	return pin;
}

uint8_t BSP_NUCLEO_F446RE_SPI1_AlternateFunction(void)
{
	return BSP_NUCLEO_F446RE_SPI1_AF;
}

STM32F4_SPI_Instance_t BSP_NUCLEO_F446RE_SPI1_Instance(void)
{
	return STM32F4_SPI_INSTANCE_SPI1;
}
