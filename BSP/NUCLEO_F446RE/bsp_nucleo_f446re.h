/**
 * @file    bsp_nucleo_f446re.h
 * @brief   NUCLEO-F446RE board clock configuration and GPIO pin map.
 * @ingroup bsp_nucleo_f446re
 *
 * Board clock facts for NUCLEO-F446RE (MB1136 C-02 and later): the 8 MHz HSE
 * is supplied by the on-board ST-LINK MCO in bypass mode, with no populated
 * crystal by default. The PLL produces 168 MHz SYSCLK without overdrive.
 */

#ifndef BSP_NUCLEO_F446RE_H
#define BSP_NUCLEO_F446RE_H

#include "hal/hal_gpio.h"

#include "stm32f4_hal_clock.h"
#include "stm32f4_hal_gpio.h"
#include "stm32f4_hal_i2c.h"
#include "stm32f4_hal_spi.h"
#include "stm32f4_hal_uart.h"

/*
 * @BSP_NUCLEO_F446RE_CLOCK
 * NUCLEO-F446RE clock-tree values: 8 MHz HSE bypass, 168 MHz SYSCLK,
 * HCLK 168 MHz, APB1 42 MHz, APB2 84 MHz, PLLQ 7 for the 48 MHz domain, and
 * 5 flash wait states at VDD 2.7-3.6 V.
 */

#define BSP_NUCLEO_F446RE_HSE_HZ			8000000U
#define BSP_NUCLEO_F446RE_SYSCLK_HZ			168000000U
#define BSP_NUCLEO_F446RE_HCLK_HZ			168000000U
#define BSP_NUCLEO_F446RE_PCLK1_HZ			42000000U
#define BSP_NUCLEO_F446RE_PCLK2_HZ			84000000U
#define BSP_NUCLEO_F446RE_PLL_M				4U
#define BSP_NUCLEO_F446RE_PLL_N				168U
#define BSP_NUCLEO_F446RE_PLL_P				2U
#define BSP_NUCLEO_F446RE_PLL_Q				7U
#define BSP_NUCLEO_F446RE_AHB_DIV			1U
#define BSP_NUCLEO_F446RE_APB1_DIV			4U
#define BSP_NUCLEO_F446RE_APB2_DIV			2U
#define BSP_NUCLEO_F446RE_FLASH_LATENCY		5U

/*
 * @BSP_NUCLEO_F446RE_GPIO
 * Board GPIO pin identities. The port field uses STM32F4_GPIO_PortId_t
 * values; the pin field is the pin number within the port (0..15).
 * Only the platform backend and BSP interpret these fields.
 */

#define BSP_NUCLEO_F446RE_LED_LD2_PORT			STM32F4_GPIO_PORT_A
#define BSP_NUCLEO_F446RE_LED_LD2_PIN			5U
#define BSP_NUCLEO_F446RE_LED_LD2_ACTIVE		HAL_GPIO_HIGH /**< LD2 is active high. */

#define BSP_NUCLEO_F446RE_BUTTON_B1_PORT		STM32F4_GPIO_PORT_C
#define BSP_NUCLEO_F446RE_BUTTON_B1_PIN			13U
#define BSP_NUCLEO_F446RE_BUTTON_B1_ACTIVE		HAL_GPIO_LOW /**< B1 is active low. */

/*
 * @BSP_NUCLEO_F446RE_BUTTON_DEBOUNCE_MS
 * Debounce period for the B1 button, in milliseconds.
 */
#define BSP_NUCLEO_F446RE_BUTTON_DEBOUNCE_MS		50U

/*
 * @BSP_NUCLEO_F446RE_UART
 * Board UART pin map and AF selection. USART2 on PA2 (TX) / PA3 (RX) is
 * wired to the on-board ST-LINK Virtual COM Port. USART1 on PA9 (TX) / PA10
 * (RX) is brought out for an external adapter and is not the VCP. Both use
 * GPIO alternate function 7 on STM32F446RE.
 */

#define BSP_NUCLEO_F446RE_UART2_TX_PORT		STM32F4_GPIO_PORT_A
#define BSP_NUCLEO_F446RE_UART2_TX_PIN		2U
#define BSP_NUCLEO_F446RE_UART2_RX_PORT		STM32F4_GPIO_PORT_A
#define BSP_NUCLEO_F446RE_UART2_RX_PIN		3U
#define BSP_NUCLEO_F446RE_UART2_AF			7U

#define BSP_NUCLEO_F446RE_UART1_TX_PORT		STM32F4_GPIO_PORT_A
#define BSP_NUCLEO_F446RE_UART1_TX_PIN		9U
#define BSP_NUCLEO_F446RE_UART1_RX_PORT		STM32F4_GPIO_PORT_A
#define BSP_NUCLEO_F446RE_UART1_RX_PIN		10U
#define BSP_NUCLEO_F446RE_UART1_AF			7U

/*
 * @BSP_NUCLEO_F446RE_SPI
 * Board SPI pin map and AF selection. SPI1 uses PA5 (SCK), PA6 (MISO) and PA7
 * (MOSI) with AF5 on the board-default Arduino D13/D12/D11 pins; PA5 is
 * shared with LD2, so target verification uses SPI1 during transfers and then
 * restores PA5 to a GPIO output for the PASS/FAIL LED pattern. SPI2 uses
 * PB13 (SCK), PB14 (MISO), PB15 (MOSI) and PB12 (software chip-select, active
 * low) with AF5 on the ST morpho header (existing SPI2 example wiring); only
 * one SPI pin set is used at a time.
 */

#define BSP_NUCLEO_F446RE_SPI2_SCK_PORT			STM32F4_GPIO_PORT_B
#define BSP_NUCLEO_F446RE_SPI2_SCK_PIN			13U
#define BSP_NUCLEO_F446RE_SPI2_MISO_PORT		STM32F4_GPIO_PORT_B
#define BSP_NUCLEO_F446RE_SPI2_MISO_PIN			14U
#define BSP_NUCLEO_F446RE_SPI2_MOSI_PORT		STM32F4_GPIO_PORT_B
#define BSP_NUCLEO_F446RE_SPI2_MOSI_PIN			15U
#define BSP_NUCLEO_F446RE_SPI2_CS_PORT			STM32F4_GPIO_PORT_B
#define BSP_NUCLEO_F446RE_SPI2_CS_PIN			12U
#define BSP_NUCLEO_F446RE_SPI2_AF				5U

#define BSP_NUCLEO_F446RE_SPI1_SCK_PORT			STM32F4_GPIO_PORT_A
#define BSP_NUCLEO_F446RE_SPI1_SCK_PIN			5U
#define BSP_NUCLEO_F446RE_SPI1_MISO_PORT		STM32F4_GPIO_PORT_A
#define BSP_NUCLEO_F446RE_SPI1_MISO_PIN			6U
#define BSP_NUCLEO_F446RE_SPI1_MOSI_PORT		STM32F4_GPIO_PORT_A
#define BSP_NUCLEO_F446RE_SPI1_MOSI_PIN			7U
#define BSP_NUCLEO_F446RE_SPI1_AF				5U

/*
 * @BSP_NUCLEO_F446RE_I2C
 * Board I2C pin map and AF selection. I2C1 uses PB8 (SCL) and PB9 (SDA) with
 * AF4 on ST morpho CN10 pins 3 and 5 (also Arduino D15/D14); I2C3 uses PA8
 * (SCL) and PC9 (SDA) with AF4 on CN10 pins 23 and 1. Both pin sets are
 * open-drain and require external 4.7 kOhm pull-ups to 3.3 V; the M5-D target
 * bench wires I2C1 master to an I2C3 slave on the same board (UM1724 Rev 17
 * Table 19/29). I2C2 is not exposed: PB11 (I2C2_SDA) is not bonded in the
 * STM32F446RE LQFP64 package and CN10 pin 18 is NC/VCAP_1, so no I2C2 pin map
 * is provided.
 */

#define BSP_NUCLEO_F446RE_I2C1_SCL_PORT		STM32F4_GPIO_PORT_B
#define BSP_NUCLEO_F446RE_I2C1_SCL_PIN		8U
#define BSP_NUCLEO_F446RE_I2C1_SDA_PORT		STM32F4_GPIO_PORT_B
#define BSP_NUCLEO_F446RE_I2C1_SDA_PIN		9U
#define BSP_NUCLEO_F446RE_I2C1_AF			4U

#define BSP_NUCLEO_F446RE_I2C3_SCL_PORT		STM32F4_GPIO_PORT_A
#define BSP_NUCLEO_F446RE_I2C3_SCL_PIN		8U
#define BSP_NUCLEO_F446RE_I2C3_SDA_PORT		STM32F4_GPIO_PORT_C
#define BSP_NUCLEO_F446RE_I2C3_SDA_PIN		9U
#define BSP_NUCLEO_F446RE_I2C3_AF			4U

/**
 * @brief Get the NUCLEO-F446RE clock configuration for the platform clock API.
 *
 * @return Pointer to the board clock configuration; valid for the program lifetime.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
const STM32F4_ClockConfig_t *BSP_NUCLEO_F446RE_GetClockConfig(void);

/**
 * @brief Get the LD2 LED GPIO pin identity.
 *
 * @return Opaque pin identity (port A, pin 5).
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_LED_LD2_Pin(void);

/**
 * @brief Get the B1 button GPIO pin identity.
 *
 * @return Opaque pin identity (port C, pin 13).
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_BUTTON_B1_Pin(void);

/**
 * @brief Get the B1 button active level.
 *
 * @return HAL_GPIO_LOW (B1 is active low on NUCLEO-F446RE).
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_State_t BSP_NUCLEO_F446RE_BUTTON_B1_ActiveState(void);

/**
 * @brief Get the B1 button debounce period in milliseconds.
 *
 * @return Debounce period in ms.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
uint32_t BSP_NUCLEO_F446RE_BUTTON_DebounceMs(void);

/**
 * @brief Get the USART2 VCP TX pin identity (PA2, AF7).
 *
 * @return Opaque pin identity for USART2_TX.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_UART2_TX_Pin(void);

/**
 * @brief Get the USART2 VCP RX pin identity (PA3, AF7).
 *
 * @return Opaque pin identity for USART2_RX.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_UART2_RX_Pin(void);

/**
 * @brief Get the USART2 alternate function number (AF7).
 *
 * @return Alternate function number for USART2 TX/RX pins.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
uint8_t BSP_NUCLEO_F446RE_UART2_AlternateFunction(void);

/**
 * @brief Get the USART2 backend instance bound to the ST-LINK VCP.
 *
 * @return USART2 instance identity.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
STM32F4_UART_Instance_t BSP_NUCLEO_F446RE_UART2_Instance(void);

/**
 * @brief Get the USART1 TX pin identity (PA9, AF7; external adapter, not VCP).
 *
 * @return Opaque pin identity for USART1_TX.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_UART1_TX_Pin(void);

/**
 * @brief Get the USART1 RX pin identity (PA10, AF7; external adapter, not VCP).
 *
 * @return Opaque pin identity for USART1_RX.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_UART1_RX_Pin(void);

/**
 * @brief Get the USART1 alternate function number (AF7).
 *
 * @return Alternate function number for USART1 TX/RX pins.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
uint8_t BSP_NUCLEO_F446RE_UART1_AlternateFunction(void);

/**
 * @brief Get the USART1 backend instance (external adapter pins, not VCP).
 *
 * @return USART1 instance identity.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
STM32F4_UART_Instance_t BSP_NUCLEO_F446RE_UART1_Instance(void);

/**
 * @brief Get the SPI2 SCK pin identity (PB13, AF5).
 *
 * @return Opaque pin identity for SPI2_SCK.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI2_SCK_Pin(void);

/**
 * @brief Get the SPI2 MISO pin identity (PB14, AF5).
 *
 * @return Opaque pin identity for SPI2_MISO.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI2_MISO_Pin(void);

/**
 * @brief Get the SPI2 MOSI pin identity (PB15, AF5).
 *
 * @return Opaque pin identity for SPI2_MOSI.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI2_MOSI_Pin(void);

/**
 * @brief Get the SPI2 software chip-select GPIO pin identity (PB12, active low).
 *
 * @return Opaque pin identity for the board software CS output.
 *
 * @note Task or ISR context; read-only and non-blocking. The HAL does not
 *       toggle CS; the caller configures PB12 as a GPIO output idle high.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI2_CS_Pin(void);

/**
 * @brief Get the SPI2 alternate function number (AF5).
 *
 * @return Alternate function number for SPI2 SCK/MISO/MOSI pins.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
uint8_t BSP_NUCLEO_F446RE_SPI2_AlternateFunction(void);

/**
 * @brief Get the SPI2 backend instance.
 *
 * @return SPI2 instance identity.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
STM32F4_SPI_Instance_t BSP_NUCLEO_F446RE_SPI2_Instance(void);

/**
 * @brief Get the SPI1 SCK pin identity (PA5, AF5; shared with LD2).
 *
 * @return Opaque pin identity for SPI1_SCK.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI1_SCK_Pin(void);

/**
 * @brief Get the SPI1 MISO pin identity (PA6, AF5).
 *
 * @return Opaque pin identity for SPI1_MISO.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI1_MISO_Pin(void);

/**
 * @brief Get the SPI1 MOSI pin identity (PA7, AF5).
 *
 * @return Opaque pin identity for SPI1_MOSI.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_SPI1_MOSI_Pin(void);

/**
 * @brief Get the SPI1 alternate function number (AF5).
 *
 * @return Alternate function number for SPI1 SCK/MISO/MOSI pins.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
uint8_t BSP_NUCLEO_F446RE_SPI1_AlternateFunction(void);

/**
 * @brief Get the SPI1 backend instance (PA5 SCK shared with LD2).
 *
 * @return SPI1 instance identity.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
STM32F4_SPI_Instance_t BSP_NUCLEO_F446RE_SPI1_Instance(void);

/**
 * @brief Get the I2C1 SCL pin identity (PB8, AF4; CN10 pin 3).
 *
 * @return Opaque pin identity for I2C1_SCL.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_I2C1_SCL_Pin(void);

/**
 * @brief Get the I2C1 SDA pin identity (PB9, AF4; CN10 pin 5).
 *
 * @return Opaque pin identity for I2C1_SDA.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_I2C1_SDA_Pin(void);

/**
 * @brief Get the I2C1 alternate function number (AF4).
 *
 * @return Alternate function number for I2C1 SCL/SDA pins.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
uint8_t BSP_NUCLEO_F446RE_I2C1_AlternateFunction(void);

/**
 * @brief Get the I2C1 backend instance identity.
 *
 * @return I2C1 instance identity.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
STM32F4_I2C_Instance_t BSP_NUCLEO_F446RE_I2C1_Instance(void);

/**
 * @brief Get the I2C3 SCL pin identity (PA8, AF4; CN10 pin 23).
 *
 * @return Opaque pin identity for I2C3_SCL.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_I2C3_SCL_Pin(void);

/**
 * @brief Get the I2C3 SDA pin identity (PC9, AF4; CN10 pin 1).
 *
 * @return Opaque pin identity for I2C3_SDA.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
HAL_GPIO_Pin_t BSP_NUCLEO_F446RE_I2C3_SDA_Pin(void);

/**
 * @brief Get the I2C3 alternate function number (AF4).
 *
 * @return Alternate function number for I2C3 SCL/SDA pins.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
uint8_t BSP_NUCLEO_F446RE_I2C3_AlternateFunction(void);

/**
 * @brief Get the I2C3 backend instance identity.
 *
 * @return I2C3 instance identity.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
STM32F4_I2C_Instance_t BSP_NUCLEO_F446RE_I2C3_Instance(void);

#endif /* BSP_NUCLEO_F446RE_H */
