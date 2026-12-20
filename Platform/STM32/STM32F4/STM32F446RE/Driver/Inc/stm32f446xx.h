/**
 * @file    stm32f446xx.h
 * @brief   STM32F446RE device header: memory map, registers, and bit definitions.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_H_
#define INC_STM32F446XX_H_

#include <stddef.h>
#include <stdint.h>

#include "stm32f446xx_compiler.h"

/*
 * @DRIVER_STATUS
 * Driver return status - shared by every peripheral driver in this project.
 * All driver APIs that can fail return Status_t so callers can detect errors.
 * Existing values 0..2 are kept stable; new values are appended only.
 * STATUS_TIMEOUT is the poll budget of a blocking wait running out; it is not
 * a bad argument. STATUS_BUSY means a hardware resource is in use and a retry
 * may succeed. STATUS_INVALID_PARAM is a rejected public-boundary argument;
 * STATUS_NOT_SUPPORTED is a valid request the driver or instance cannot fulfil.
 */

typedef enum
{
	STATUS_OK				= 0, // Operation completed successfully
	STATUS_ERROR			= 1, // Hardware or driver failure without a more specific status
	STATUS_TIMEOUT			= 2, // A bounded wait spent its budget before the hardware responded
	STATUS_BUSY				= 3, // Resource is busy; a later retry may succeed
	STATUS_INVALID_PARAM	= 4, // Invalid argument at the public driver boundary
	STATUS_NOT_SUPPORTED	= 5, // Valid request not supported by this driver or instance
} Status_t;

/*********************************** Processor Specific Details ***********************************/

/*
 * @NVIC_ISER
 * ARM Cortex Mx Processor NVIC ISERx register Addresses
 */

#define NVIC_ISER0		((__vo uint32_t*)0xE000E100U)
#define NVIC_ISER1		((__vo uint32_t*)0xE000E104U)
#define NVIC_ISER2		((__vo uint32_t*)0xE000E108U)
#define NVIC_ISER3		((__vo uint32_t*)0xE000E10CU)

/*
 * @NVIC_ICER
 * ARM Cortex Mx Processor NVIC ICERx register Addresses
 */

#define NVIC_ICER0		((__vo uint32_t*)0xE000E180U)
#define NVIC_ICER1		((__vo uint32_t*)0xE000E184U)
#define NVIC_ICER2		((__vo uint32_t*)0xE000E188U)
#define NVIC_ICER3		((__vo uint32_t*)0xE000E18CU)

/*
 * @NVIC_PR_ADDR
 * ARM Cortex Mx Processor Priority Register Address Calculation
 */

#define NVIC_PR_BASE_ADDR		((__vo uint32_t*)0xE000E400U)

/*
 * @NVIC_PR_BITS
 * ARM Cortex Mx Processor number of priority bits implemented in Priority Register
 */

#define NO_PR_BITS_IMPLEMENTED		4

/*
 * @SYSTICK_REGS
 * ARM Cortex-M SysTick register addresses (ARMv7-M, ARM ARM), held as pointers the way the
 * NVIC_ISERx block above holds its registers
 */

#define SYSTICK_CTRL		((__vo uint32_t*)0xE000E010U)
#define SYSTICK_LOAD		((__vo uint32_t*)0xE000E014U)
#define SYSTICK_VAL			((__vo uint32_t*)0xE000E018U)

/*
 * @SYSTICK_CTRL_BITS
 * ARM Cortex-M SysTick CTRL register bit positions (ARMv7-M, ARM ARM)
 */

#define SYSTICK_CTRL_CLKSOURCE		2
#define SYSTICK_CTRL_TICKINT		1
#define SYSTICK_CTRL_ENABLE			0
#define SYSTICK_CTRL_COUNTFLAG		16

/*
 * @SYSTICK_LOAD_MAX
 * Largest value the 24-bit LOAD field can hold
 */

#define SYSTICK_LOAD_MAX		0xFFFFFF

/*
 * @MEM_BASE_ADDRS
 * Base addresses of Flash and SRAM memories
 */

#define FLASH_BASEADDR			0x08000000	// Flash Address
#define FLASH_REGS_BASEADDR		0x40023C00	// Flash control registers
#define SRAM1_BASEADDR			0x20000000	// SRAM1 Address
#define SRAM2_BASEADDR			0x2001C000	// SRAM2 Address
#define ROM_BASEADDR			0x1FFF0000
#define SRAM					SRAM1_BASEADDR

/*
 * @BUS_BASE_ADDRS
 * AHBx and APBx Bus Peripheral base addresses
 */

#define PERIPH_BASEADDR			0x40000000
#define APB1PERIPH_BASEADDR		PERIPH_BASEADDR
#define APB2PERIPH_BASEADDR		0x40010000
#define AHB1PERIPH_BASEADDR		0x40020000
#define AHB2PERIPH_BASEADDR		0x50000000

/*
 * @AHB1_PERIPH_ADDRS
 * Base addresses of peripherals which are hanging on AHB1 bus
 */

#define GPIOA_BASEADDR		(AHB1PERIPH_BASEADDR + 0x00)
#define GPIOB_BASEADDR		(AHB1PERIPH_BASEADDR + 0x0400)
#define GPIOC_BASEADDR		(AHB1PERIPH_BASEADDR + 0x0800)
#define GPIOD_BASEADDR		(AHB1PERIPH_BASEADDR + 0x0C00)
#define GPIOE_BASEADDR		(AHB1PERIPH_BASEADDR + 0x1000)
#define GPIOF_BASEADDR		(AHB1PERIPH_BASEADDR + 0x1400)
#define GPIOG_BASEADDR		(AHB1PERIPH_BASEADDR + 0x1800)
#define GPIOH_BASEADDR		(AHB1PERIPH_BASEADDR + 0x1C00)
#define RCC_BASEADDR		(AHB1PERIPH_BASEADDR + 0x3800)

/*
 * @APB1_PERIPH_ADDRS
 * Base addresses of peripherals which are hanging on APB1 bus
 */

#define I2C1_BASEADDR		(APB1PERIPH_BASEADDR + 0x5400)
#define I2C2_BASEADDR		(APB1PERIPH_BASEADDR + 0x5800)
#define I2C3_BASEADDR		(APB1PERIPH_BASEADDR + 0x5C00)
#define PWR_BASEADDR		(APB1PERIPH_BASEADDR + 0x7000)

#define SPI2_BASEADDR		(APB1PERIPH_BASEADDR + 0x3800)
#define SPI3_BASEADDR		(APB1PERIPH_BASEADDR + 0x3C00)
#define DMA1_BASEADDR		(AHB1PERIPH_BASEADDR + 0x6000)
#define DMA2_BASEADDR		(AHB1PERIPH_BASEADDR + 0x6400)

#define USART2_BASEADDR		(APB1PERIPH_BASEADDR + 0x4400)
#define USART3_BASEADDR		(APB1PERIPH_BASEADDR + 0x4800)
#define UART4_BASEADDR		(APB1PERIPH_BASEADDR + 0x4C00)
#define UART5_BASEADDR		(APB1PERIPH_BASEADDR + 0x5000)

/*
 * @TIM_PERIPH_ADDRS_APB1
 * Base addresses of timer peripherals hanging on APB1 bus
 */

#define TIM2_BASEADDR		(APB1PERIPH_BASEADDR + 0x00)
#define TIM3_BASEADDR		(APB1PERIPH_BASEADDR + 0x0400)
#define TIM4_BASEADDR		(APB1PERIPH_BASEADDR + 0x0800)
#define TIM5_BASEADDR		(APB1PERIPH_BASEADDR + 0x0C00)
#define TIM6_BASEADDR		(APB1PERIPH_BASEADDR + 0x1000)
#define TIM7_BASEADDR		(APB1PERIPH_BASEADDR + 0x1400)
#define TIM12_BASEADDR		(APB1PERIPH_BASEADDR + 0x1800)
#define TIM13_BASEADDR		(APB1PERIPH_BASEADDR + 0x1C00)
#define TIM14_BASEADDR		(APB1PERIPH_BASEADDR + 0x2000)

/*
 * @APB2_PERIPH_ADDRS
 * Base addresses of peripherals which are hanging on APB2 bus
 */

#define EXTI_BASEADDR		(APB2PERIPH_BASEADDR + 0x3C00)
#define SPI1_BASEADDR		(APB2PERIPH_BASEADDR + 0x3000)
#define SPI4_BASEADDR		(APB2PERIPH_BASEADDR + 0x3400)
#define SYSCFG_BASEADDR		(APB2PERIPH_BASEADDR + 0x3800)
#define USART1_BASEADDR		(APB2PERIPH_BASEADDR + 0x1000)
#define USART6_BASEADDR		(APB2PERIPH_BASEADDR + 0x1400)

/*
 * @TIM_PERIPH_ADDRS_APB2
 * Base addresses of timer peripherals hanging on APB2 bus
 */

#define TIM1_BASEADDR		(APB2PERIPH_BASEADDR + 0x00)
#define TIM8_BASEADDR		(APB2PERIPH_BASEADDR + 0x0400)
#define TIM9_BASEADDR		(APB2PERIPH_BASEADDR + 0x4C00)
#define TIM10_BASEADDR		(APB2PERIPH_BASEADDR + 0x5000)
#define TIM11_BASEADDR		(APB2PERIPH_BASEADDR + 0x5400)

/*
 * @ADC_PERIPH_ADDRS_APB2
 * Base addresses of ADC peripherals hanging on APB2 bus
 */

#define ADC1_BASEADDR			(APB2PERIPH_BASEADDR + 0x2000)
#define ADC2_BASEADDR			(APB2PERIPH_BASEADDR + 0x2100)
#define ADC3_BASEADDR			(APB2PERIPH_BASEADDR + 0x2200)
#define ADC_COMMON_BASEADDR		(APB2PERIPH_BASEADDR + 0x2300)
#define CRC_BASEADDR			(AHB1PERIPH_BASEADDR + 0x3000)

/*************************** Peripheral register definition structures ****************************/

/*
 * Peripheral register definition structure for GPIOx
 */
typedef struct
{
	__vo uint32_t	MODER;					// GPIO port mode register (offset 0x00)
	__vo uint32_t	OTYPER;					// GPIO port output type register (offset 0x04)
	__vo uint32_t	OSPEEDR;				// GPIO port output speed register (offset 0x08)
	__vo uint32_t	PUPDR;					// GPIO port pull-up/pull-down register (offset 0x0C)
	__vo uint32_t	IDR;					// GPIO port input data register (offset 0x10)
	__vo uint32_t	ODR;					// GPIO port output data register (offset 0x14)
	__vo uint32_t	BSRR;					// GPIO port bit set/reset register (offset 0x18)
	__vo uint32_t	LCKR;					// GPIO port configuration lock register (offset 0x1C)
	__vo uint32_t	AFR[2];					// AFR[0]/AFR[1]: alternate function low/high register (0x20-0x24)
} GPIO_RegDef_t;

/*
 * Peripheral register definition structure for RCC
 */
typedef struct
{
	__vo uint32_t	CR;							// RCC clock control register (offset 0x00)
	__vo uint32_t	PLLCFGR;					// RCC PLL configuration register (offset 0x04)
	__vo uint32_t	CFGR;						// RCC clock configuration register (offset 0x08)
	__vo uint32_t	CIR;						// RCC clock interrupt register (offset 0x0C)
	__vo uint32_t	AHB1RSTR;					// RCC AHB1 peripheral reset register (offset 0x10)
	__vo uint32_t	AHB2RSTR;					// RCC AHB2 peripheral reset register (offset 0x14)
	__vo uint32_t	AHB3RSTR;					// RCC AHB3 peripheral reset register (offset 0x18)
	uint32_t		RESERVED0;					// Reserved, 0x1C
	__vo uint32_t	APB1RSTR;					// RCC APB1 peripheral reset register (offset 0x20)
	__vo uint32_t	APB2RSTR;					// RCC APB2 peripheral reset register (offset 0x24)
	uint32_t		RESERVED1[2];				// Reserved, 0x28-0x2C
	__vo uint32_t	AHB1ENR;					// RCC AHB1 peripheral clock enable register (offset 0x30)
	__vo uint32_t	AHB2ENR;					// RCC AHB2 peripheral clock enable register (offset 0x34)
	__vo uint32_t	AHB3ENR;					// RCC AHB3 peripheral clock enable register (offset 0x38)
	uint32_t		RESERVED2;					// Reserved, 0x3C
	__vo uint32_t	APB1ENR;					// RCC APB1 peripheral clock enable register (offset 0x40)
	__vo uint32_t	APB2ENR;					// RCC APB2 peripheral clock enable register (offset 0x44)
	uint32_t		RESERVED3[2];				// Reserved, 0x48-0x4C
	__vo uint32_t	AHB1LPENR;					// RCC AHB1 peripheral clock enable in low power mode (offset 0x50)
	__vo uint32_t	AHB2LPENR;					// RCC AHB2 peripheral clock enable in low power mode (offset 0x54)
	__vo uint32_t	AHB3LPENR;					// RCC AHB3 peripheral clock enable in low power mode (offset 0x58)
	uint32_t		RESERVED4;					// Reserved, 0x5C
	__vo uint32_t	APB1LPENR;					// RCC APB1 peripheral clock enable in low power mode (offset 0x60)
	__vo uint32_t	APB2LPENR;					// RCC APB2 peripheral clock enable in low power mode (offset 0x64)
	uint32_t		RESERVED5[2];				// Reserved, 0x68-0x6C
	__vo uint32_t	BDCR;						// RCC Backup domain control register (offset 0x70)
	__vo uint32_t	CSR;						// RCC clock control and status register (offset 0x74)
	uint32_t		RESERVED6[2];				// Reserved, 0x78-0x7C
	__vo uint32_t	SSCGR;						// RCC spread spectrum clock generation register (offset 0x80)
	__vo uint32_t	PLLI2SCFGR;					// RCC PLLI2S configuration register (offset 0x84)
	__vo uint32_t	PLLSAICFGR;					// RCC PLL configuration register (offset 0x88)
	__vo uint32_t	DCKCFGR;					// RCC dedicated clock configuration register (offset 0x8C)
	__vo uint32_t	CKGATENR;					// RCC clocks gated enable register (offset 0x90)
	__vo uint32_t	DCKCFGR2;					// RCC dedicated clocks configuration register 2 (offset 0x94)
} RCC_RegDef_t;

/*
 * Peripheral register definition structure for EXTI
 */
typedef struct
{
	__vo uint32_t	IMR;				// Interrupt mask register (offset 0x00)
	__vo uint32_t	EMR;				// Event mask register (offset 0x04)
	__vo uint32_t	RTSR;				// Rising trigger selection register (offset 0x08)
	__vo uint32_t	FTSR;				// Falling trigger selection register (offset 0x0C)
	__vo uint32_t	SWIER;				// Software interrupt event register (offset 0x10)
	__vo uint32_t	PR;					// Pending register (offset 0x14)
} EXTI_RegDef_t;

/*
 * Peripheral register definition structure for SPI
 */
typedef struct
{
	__vo uint32_t	CR1;					// SPI control register 1 (offset 0x00)
	__vo uint32_t	CR2;					// SPI control register 2 (offset 0x04)
	__vo uint32_t	SR;						// SPI status register (offset 0x08)
	__vo uint32_t	DR;						// SPI data register (offset 0x0C)
	__vo uint32_t	CRCPR;					// SPI CRC polynomial register (offset 0x10)
	__vo uint32_t	RXCRCR;					// SPI RX CRC register (offset 0x14)
	__vo uint32_t	TXCRCR;					// SPI TX CRC register (offset 0x18)
	__vo uint32_t	I2SCFGR;				// SPI_I2S configuration register (offset 0x1C)
	__vo uint32_t	I2SPR;					// SPI_I2S prescaler register (offset 0x20)
} SPI_RegDef_t;

/*
 * Peripheral register definition structure for SYSCFG
 */
typedef struct
{
	__vo uint32_t	MEMRMP;						// SYSCFG memory remap register (offset 0x00)
	__vo uint32_t	PMC;						// SYSCFG peripheral mode configuration register (offset 0x04)
	__vo uint32_t	EXTICR[4];					// EXTICR[0..3]: EXTI line config registers (0x08-0x14)
	uint32_t		RESERVED1[2];				// Reserved, 0x18-0x1C
	__vo uint32_t	CMPCR;						// Compensation cell control register (offset 0x20)
	uint32_t		RESERVED2[2];				// Reserved, 0x24-0x28
	__vo uint32_t	CFGR;						// SYSCFG configuration register (offset 0x2C)
} SYSCFG_RegDef_t;

/*
 * Peripheral register definition structure for I2C
 */
typedef struct
{
	__vo uint32_t	CR1;				// I2C control register 1 (offset 0x00)
	__vo uint32_t	CR2;				// I2C control register 2 (offset 0x04)
	__vo uint32_t	OAR1;				// I2C own address register 1 (offset 0x08)
	__vo uint32_t	OAR2;				// I2C own address register 2 (offset 0x0C)
	__vo uint32_t	DR;					// I2C data register (offset 0x10)
	__vo uint32_t	SR1;				// I2C status register 1 (offset 0x14)
	__vo uint32_t	SR2;				// I2C status register 2 (offset 0x18)
	__vo uint32_t	CCR;				// I2C clock control register (offset 0x1C)
	__vo uint32_t	TRISE;				// I2C TRISE register (offset 0x20)
	__vo uint32_t	FLTR;				// I2C FLTR register (offset 0x24)
} I2C_RegDef_t;

/*
 * Peripheral register definition structure for USART
 */
typedef struct
{
	__vo uint32_t	SR;					// Status register (offset 0x00)
	__vo uint32_t	DR;					// Data register (offset 0x04)
	__vo uint32_t	BRR;				// Baud rate register (offset 0x08)
	__vo uint32_t	CR1;				// Control register 1 (offset 0x0C)
	__vo uint32_t	CR2;				// Control register 2 (offset 0x10)
	__vo uint32_t	CR3;				// Control register 3 (offset 0x14)
	__vo uint32_t	GTPR;				// Guard time and prescaler register (offset 0x18)
} USART_RegDef_t;

/*
 * Peripheral register definition structure for TIMx (basic/general-purpose timers)
 */

typedef struct
{
	__vo uint32_t	CR1;				// TIM control register 1 (offset 0x00)
	__vo uint32_t	CR2;				// TIM control register 2 (offset 0x04)
	__vo uint32_t	SMCR;				// TIM slave mode control register (offset 0x08)
	__vo uint32_t	DIER;				// TIM DMA/interrupt enable register (offset 0x0C)
	__vo uint32_t	SR;					// TIM status register (offset 0x10)
	__vo uint32_t	EGR;				// TIM event generation register (offset 0x14)
	__vo uint32_t	CCMR1;				// TIM capture/compare mode register 1 (offset 0x18)
	__vo uint32_t	CCMR2;				// TIM capture/compare mode register 2 (offset 0x1C)
	__vo uint32_t	CCER;				// TIM capture/compare enable register (offset 0x20)
	__vo uint32_t	CNT;				// TIM counter (offset 0x24)
	__vo uint32_t	PSC;				// TIM prescaler (offset 0x28)
	__vo uint32_t	ARR;				// TIM auto-reload register (offset 0x2C)
	__vo uint32_t	RCR;				// TIM repetition counter register (offset 0x30)
	__vo uint32_t	CCR1;				// TIM capture/compare register 1 (offset 0x34)
	__vo uint32_t	CCR2;				// TIM capture/compare register 2 (offset 0x38)
	__vo uint32_t	CCR3;				// TIM capture/compare register 3 (offset 0x3C)
	__vo uint32_t	CCR4;				// TIM capture/compare register 4 (offset 0x40)
	__vo uint32_t	BDTR;				// TIM break and dead-time register (offset 0x44)
	__vo uint32_t	DCR;				// TIM DMA control register (offset 0x48)
	__vo uint32_t	DMAR;				// TIM DMA address for full transfer register (offset 0x4C)
} TIM_RegDef_t;

/*
 * Peripheral register definition structure for ADCx
 */

typedef struct
{
	__vo uint32_t	SR;					// ADC status register (offset 0x00)
	__vo uint32_t	CR1;				// ADC control register 1 (offset 0x04)
	__vo uint32_t	CR2;				// ADC control register 2 (offset 0x08)
	__vo uint32_t	SMPR1;				// ADC sample time register 1 (offset 0x0C)
	__vo uint32_t	SMPR2;				// ADC sample time register 2 (offset 0x10)
	__vo uint32_t	JOFR1;				// ADC injected channel data offset register 1 (offset 0x14)
	__vo uint32_t	JOFR2;				// ADC injected channel data offset register 2 (offset 0x18)
	__vo uint32_t	JOFR3;				// ADC injected channel data offset register 3 (offset 0x1C)
	__vo uint32_t	JOFR4;				// ADC injected channel data offset register 4 (offset 0x20)
	__vo uint32_t	HTR;				// ADC watchdog higher threshold register (offset 0x24)
	__vo uint32_t	LTR;				// ADC watchdog lower threshold register (offset 0x28)
	__vo uint32_t	SQR1;				// ADC regular sequence register 1 (offset 0x2C)
	__vo uint32_t	SQR2;				// ADC regular sequence register 2 (offset 0x30)
	__vo uint32_t	SQR3;				// ADC regular sequence register 3 (offset 0x34)
	__vo uint32_t	JSQR;				// ADC injected sequence register (offset 0x38)
	__vo uint32_t	JDR1;				// ADC injected data register 1 (offset 0x3C)
	__vo uint32_t	JDR2;				// ADC injected data register 2 (offset 0x40)
	__vo uint32_t	JDR3;				// ADC injected data register 3 (offset 0x44)
	__vo uint32_t	JDR4;				// ADC injected data register 4 (offset 0x48)
	__vo uint32_t	DR;					// ADC regular data register (offset 0x4C)
} ADC_RegDef_t;

/*
 * Peripheral register definition structure for ADCx common
 */
typedef struct
{
	__vo uint32_t	CSR;				// ADC common status register (offset 0x00)
	__vo uint32_t	CCR;				// ADC common control register (offset 0x04)
	__vo uint32_t	CDR;				// ADC common regular data register (offset 0x08)
} ADC_CommonRegDef_t;

/*
 * Peripheral register definition structure for PWR
 */
typedef struct
{
	__vo uint32_t	CR;					// Power control register (offset 0x00)
	__vo uint32_t	CSR;				// Power control/status register (offset 0x04)
} PWR_RegDef_t;

/*
 * Peripheral register definition structure for DMAx
 */
typedef struct
{
	__vo uint32_t	CR;					// DMA stream x configuration register (offset 0x00 + stream)
	__vo uint32_t	NDTR;				// DMA stream x number of data register (offset 0x04)
	__vo uint32_t	PAR;				// DMA stream x peripheral address register (offset 0x08)
	__vo uint32_t	M0AR;				// DMA stream x memory 0 address register (offset 0x0C)
	__vo uint32_t	M1AR;				// DMA stream x memory 1 address register (offset 0x10)
	__vo uint32_t	FCR;				// DMA stream x FIFO control register (offset 0x14)
} DMA_StreamRegDef_t;

typedef struct
{
	__vo uint32_t		LISR;				// DMA low interrupt status register (offset 0x00)
	__vo uint32_t		HISR;				// DMA high interrupt status register (offset 0x04)
	__vo uint32_t		LIFCR;				// DMA low interrupt flag clear register (offset 0x08)
	__vo uint32_t		HIFCR;				// DMA high interrupt flag clear register (offset 0x0C)
	DMA_StreamRegDef_t	S[8];				// 8 streams, each 0x18 bytes apart
} DMA_RegDef_t;

/*
 * Peripheral register definition structure for CRC
 */
typedef struct
{
	__vo uint32_t	DR;					// CRC data register (offset 0x00)
	__vo uint32_t	IDR;				// CRC independent data register (offset 0x04)
	__vo uint32_t	CR;					// CRC control register (offset 0x08)
} CRC_RegDef_t;

/*
 * Peripheral register definition structure for FLASH control registers
 */
typedef struct
{
	__vo uint32_t	ACR;					// Flash access control register (offset 0x00)
	__vo uint32_t	KEYR;					// Flash key register (offset 0x04)
	__vo uint32_t	OPTKEYR;				// Flash option key register (offset 0x08)
	__vo uint32_t	SR;						// Flash status register (offset 0x0C)
	__vo uint32_t	CR;						// Flash control register (offset 0x10)
	__vo uint32_t	OPTCR;					// Flash option control register (offset 0x14)
} FLASH_RegDef_t;

/*
 * @FLASH_ACR_BITS
 * FLASH ACR field positions and encodings used for clock latency and cache
 * configuration.
 */

#define FLASH_ACR_LATENCY			0
#define FLASH_ACR_PRFTEN			8
#define FLASH_ACR_ICEN				9
#define FLASH_ACR_DCEN				10
#define FLASH_ACR_LATENCY_MASK		0x07
#define FLASH_ACR_LATENCY_5WS		0x05

/*
 * @PERIPH_REGDEF_INSTANCES
 * Peripheral definitions (Peripheral base addresses typecast to xxx_RegDef_t)
 */

#define GPIOA		((GPIO_RegDef_t*)GPIOA_BASEADDR)
#define GPIOB		((GPIO_RegDef_t*)GPIOB_BASEADDR)
#define GPIOC		((GPIO_RegDef_t*)GPIOC_BASEADDR)
#define GPIOD		((GPIO_RegDef_t*)GPIOD_BASEADDR)
#define GPIOE		((GPIO_RegDef_t*)GPIOE_BASEADDR)
#define GPIOF		((GPIO_RegDef_t*)GPIOF_BASEADDR)
#define GPIOG		((GPIO_RegDef_t*)GPIOG_BASEADDR)
#define GPIOH		((GPIO_RegDef_t*)GPIOH_BASEADDR)

#define RCC			((RCC_RegDef_t*)RCC_BASEADDR)
#define EXTI		((EXTI_RegDef_t*)EXTI_BASEADDR)
#define SYSCFG		((SYSCFG_RegDef_t*)SYSCFG_BASEADDR)
#define PWR			((PWR_RegDef_t*)PWR_BASEADDR)

#define SPI1		((SPI_RegDef_t*)SPI1_BASEADDR)
#define SPI2		((SPI_RegDef_t*)SPI2_BASEADDR)
#define SPI3		((SPI_RegDef_t*)SPI3_BASEADDR)
#define SPI4		((SPI_RegDef_t*)SPI4_BASEADDR)

#define DMA1		((DMA_RegDef_t*)DMA1_BASEADDR)
#define DMA2		((DMA_RegDef_t*)DMA2_BASEADDR)

#define I2C1		((I2C_RegDef_t*)I2C1_BASEADDR)
#define I2C2		((I2C_RegDef_t*)I2C2_BASEADDR)
#define I2C3		((I2C_RegDef_t*)I2C3_BASEADDR)

#define USART1		((USART_RegDef_t*)USART1_BASEADDR)
#define USART2		((USART_RegDef_t*)USART2_BASEADDR)
#define USART3		((USART_RegDef_t*)USART3_BASEADDR)
#define UART4		((USART_RegDef_t*)UART4_BASEADDR)
#define UART5		((USART_RegDef_t*)UART5_BASEADDR)
#define USART6		((USART_RegDef_t*)USART6_BASEADDR)

#define TIM1		((TIM_RegDef_t*)TIM1_BASEADDR)
#define TIM2		((TIM_RegDef_t*)TIM2_BASEADDR)
#define TIM3		((TIM_RegDef_t*)TIM3_BASEADDR)
#define TIM4		((TIM_RegDef_t*)TIM4_BASEADDR)
#define TIM5		((TIM_RegDef_t*)TIM5_BASEADDR)
#define TIM6		((TIM_RegDef_t*)TIM6_BASEADDR)
#define TIM7		((TIM_RegDef_t*)TIM7_BASEADDR)
#define TIM8		((TIM_RegDef_t*)TIM8_BASEADDR)
#define TIM9		((TIM_RegDef_t*)TIM9_BASEADDR)
#define TIM10		((TIM_RegDef_t*)TIM10_BASEADDR)
#define TIM11		((TIM_RegDef_t*)TIM11_BASEADDR)
#define TIM12		((TIM_RegDef_t*)TIM12_BASEADDR)
#define TIM13		((TIM_RegDef_t*)TIM13_BASEADDR)
#define TIM14		((TIM_RegDef_t*)TIM14_BASEADDR)

#define ADC1			((ADC_RegDef_t*)ADC1_BASEADDR)
#define ADC2			((ADC_RegDef_t*)ADC2_BASEADDR)
#define ADC3			((ADC_RegDef_t*)ADC3_BASEADDR)
#define ADC_COMMON		((ADC_CommonRegDef_t*)ADC_COMMON_BASEADDR)

#define CRC			((CRC_RegDef_t*)CRC_BASEADDR)
#define FLASH		((FLASH_RegDef_t*)FLASH_REGS_BASEADDR)

/**************************** RCC clock enable and reset bit positions ****************************/

/*
 * @RCC_AHB1ENR_BITS
 * RCC AHB1ENR bit positions used by the GPIO clock control
 */

#define RCC_AHB1ENR_GPIOAEN		0
#define RCC_AHB1ENR_GPIOBEN		1
#define RCC_AHB1ENR_GPIOCEN		2
#define RCC_AHB1ENR_GPIODEN		3
#define RCC_AHB1ENR_GPIOEEN		4
#define RCC_AHB1ENR_GPIOFEN		5
#define RCC_AHB1ENR_GPIOGEN		6
#define RCC_AHB1ENR_GPIOHEN		7
#define RCC_AHB1ENR_CRCEN		12
#define RCC_AHB1ENR_DMA1EN		21
#define RCC_AHB1ENR_DMA2EN		22

/*
 * @RCC_APB1ENR_BITS
 * RCC APB1ENR bit positions used by the I2C/SPI/USART clock control
 */

#define RCC_APB1ENR_SPI2EN			14
#define RCC_APB1ENR_SPI3EN			15
#define RCC_APB1ENR_USART2EN		17
#define RCC_APB1ENR_USART3EN		18
#define RCC_APB1ENR_UART4EN			19
#define RCC_APB1ENR_UART5EN			20
#define RCC_APB1ENR_I2C1EN			21
#define RCC_APB1ENR_I2C2EN			22
#define RCC_APB1ENR_I2C3EN			23
#define RCC_APB1ENR_PWR				28

/****************************************** TIMx on APB1 ******************************************/

#define RCC_APB1ENR_TIM2EN		0
#define RCC_APB1ENR_TIM3EN		1
#define RCC_APB1ENR_TIM4EN		2
#define RCC_APB1ENR_TIM5EN		3
#define RCC_APB1ENR_TIM6EN		4
#define RCC_APB1ENR_TIM7EN		5
#define RCC_APB1ENR_TIM12EN		6
#define RCC_APB1ENR_TIM13EN		7
#define RCC_APB1ENR_TIM14EN		8

/*
 * @RCC_APB2ENR_BITS
 * RCC APB2ENR bit positions used by the SPI/USART/SYSCFG clock control
 */

#define RCC_APB2ENR_USART1EN		4
#define RCC_APB2ENR_USART6EN		5
#define RCC_APB2ENR_SPI1EN			12
#define RCC_APB2ENR_SPI4EN			13
#define RCC_APB2ENR_SYSCFGEN		14

/*************************************** TIMx/ADCx on APB2 ****************************************/

#define RCC_APB2ENR_TIM1EN		0
#define RCC_APB2ENR_TIM8EN		1
#define RCC_APB2ENR_TIM9EN		16
#define RCC_APB2ENR_TIM10EN		17
#define RCC_APB2ENR_TIM11EN		18
#define RCC_APB2ENR_ADC1EN		8
#define RCC_APB2ENR_ADC2EN		9
#define RCC_APB2ENR_ADC3EN		10

/*
 * @RCC_AHB1RSTR_BITS
 * RCC AHB1RSTR bit positions used by the GPIO peripheral reset
 */

#define RCC_AHB1RSTR_GPIOARST		0
#define RCC_AHB1RSTR_GPIOBRST		1
#define RCC_AHB1RSTR_GPIOCRST		2
#define RCC_AHB1RSTR_GPIODRST		3
#define RCC_AHB1RSTR_GPIOERST		4
#define RCC_AHB1RSTR_GPIOFRST		5
#define RCC_AHB1RSTR_GPIOGRST		6
#define RCC_AHB1RSTR_GPIOHRST		7
#define RCC_AHB1RSTR_CRCRST			12
#define RCC_AHB1RSTR_DMA1RST		21
#define RCC_AHB1RSTR_DMA2RST		22

/*
 * @RCC_APB1RSTR_BITS
 * RCC APB1RSTR bit positions used by the I2C/SPI/USART peripheral reset
 */

#define RCC_APB1RSTR_SPI2RST		14
#define RCC_APB1RSTR_SPI3RST		15
#define RCC_APB1RSTR_USART2RST		17
#define RCC_APB1RSTR_USART3RST		18
#define RCC_APB1RSTR_UART4RST		19
#define RCC_APB1RSTR_UART5RST		20
#define RCC_APB1RSTR_I2C1RST		21
#define RCC_APB1RSTR_I2C2RST		22
#define RCC_APB1RSTR_I2C3RST		23
#define RCC_APB1RSTR_PWRRST			28

/****************************************** TIMx on APB1 ******************************************/

#define RCC_APB1RSTR_TIM2RST		0
#define RCC_APB1RSTR_TIM3RST		1
#define RCC_APB1RSTR_TIM4RST		2
#define RCC_APB1RSTR_TIM5RST		3
#define RCC_APB1RSTR_TIM6RST		4
#define RCC_APB1RSTR_TIM7RST		5
#define RCC_APB1RSTR_TIM12RST		6
#define RCC_APB1RSTR_TIM13RST		7
#define RCC_APB1RSTR_TIM14RST		8

/*
 * @RCC_APB2RSTR_BITS
 * RCC APB2RSTR bit positions used by the SPI/USART/SYSCFG peripheral reset
 */

#define RCC_APB2RSTR_USART1RST		4
#define RCC_APB2RSTR_USART6RST		5
#define RCC_APB2RSTR_SPI1RST		12
#define RCC_APB2RSTR_SPI4RST		13
#define RCC_APB2RSTR_SYSCFGRST		14

/*************************************** TIMx/ADCx on APB2 ****************************************/

#define RCC_APB2RSTR_TIM1RST		0
#define RCC_APB2RSTR_TIM8RST		1
#define RCC_APB2RSTR_TIM9RST		16
#define RCC_APB2RSTR_TIM10RST		17
#define RCC_APB2RSTR_TIM11RST		18
#define RCC_APB2RSTR_ADC1RST		8
#define RCC_APB2RSTR_ADC2RST		9
#define RCC_APB2RSTR_ADC3RST		10

/*
 * @RCC_CR_BITS
 * RCC CR bit positions used by the clock tree read-back of the RCC driver
 */

#define RCC_CR_HSIRDY		1
#define RCC_CR_HSEON		16
#define RCC_CR_HSERDY		17
#define RCC_CR_HSEBYP		18
#define RCC_CR_CSSON		19
#define RCC_CR_PLLON		24
#define RCC_CR_PLLRDY		25

/* @RCC_BDCR_BITS
 * RCC Backup domain control register bit positions used by RCC_LSEConfig / RTC setup
 */

#define RCC_BDCR_LSEON		0
#define RCC_BDCR_LSERDY		1
#define RCC_BDCR_LSEBYP		2
#define RCC_BDCR_RTCSEL		8
#define RCC_BDCR_RTCEN		15
#define RCC_BDCR_BDRST		16

/* @RCC_CSR_BITS
 * RCC clock control and status register bit positions used by RCC_LSIConfig
 */

#define RCC_CSR_LSION		0
#define RCC_CSR_LSIRDY		1
#define RCC_CSR_RMVF		23

/*
 * @RCC_CFGR_BITS
 * RCC CFGR bit positions used by the clock tree read-back of the RCC driver
 */

#define RCC_CFGR_SW			0
#define RCC_CFGR_SWS		2
#define RCC_CFGR_HPRE		4
#define RCC_CFGR_PPRE1		10
#define RCC_CFGR_PPRE2		13

/*
 * @RCC_CFGR_PRESCALER_ENCODING
 * RCC_CFGR field encodings for the AHB and APB prescalers.
 */

#define RCC_CFGR_HPRE_DIV1			0x00
#define RCC_CFGR_HPRE_DIV2			0x08
#define RCC_CFGR_HPRE_DIV4			0x09
#define RCC_CFGR_HPRE_DIV8			0x0A
#define RCC_CFGR_HPRE_DIV16			0x0B
#define RCC_CFGR_HPRE_DIV64			0x0C
#define RCC_CFGR_HPRE_DIV128		0x0D
#define RCC_CFGR_HPRE_DIV256		0x0E
#define RCC_CFGR_HPRE_DIV512		0x0F
#define RCC_CFGR_PPRE_DIV1			0x00
#define RCC_CFGR_PPRE_DIV2			0x04
#define RCC_CFGR_PPRE_DIV4			0x05
#define RCC_CFGR_PPRE_DIV8			0x06
#define RCC_CFGR_PPRE_DIV16			0x07

/*
 * @RCC_PLLCFGR_BITS
 * RCC PLLCFGR bit positions used by the clock tree configuration and read-back.
 */

#define RCC_PLLCFGR_PLLM		0
#define RCC_PLLCFGR_PLLN		6
#define RCC_PLLCFGR_PLLP		16
#define RCC_PLLCFGR_PLLSRC		22
#define RCC_PLLCFGR_PLLQ		24

/*
 * @SYSCFG_PCLK_EN
 * Clock Enable Macros for SYSCFG peripheral
 */

#define SYSCFG_PCLK_EN()		(RCC->APB2ENR |= (1U << RCC_APB2ENR_SYSCFGEN))

/*
 * @GPIO_BASEADDR_TO_CODE
 * Returns the SYSCFG EXTICR port code of a GPIO base address (GPIOA -> 0 ... GPIOH -> 7)
 */

#define GPIO_BASEADDR_TO_CODE(x)		(((x) == GPIOA)?0:\
										((x) == GPIOB)?1:\
										((x) == GPIOC)?2:\
										((x) == GPIOD)?3:\
										((x) == GPIOE)?4:\
										((x) == GPIOF)?5:\
										((x) == GPIOG)?6:\
										((x) == GPIOH)?7:0)

/************************** Bit position definitions of GPIO peripheral ***************************/
/*
 * @IRQ_NUMBERS
 * IRQ(Interrupt Request) Numbers of STM32F446xx MCU
 */

#define NVIC_IRQ_LINE_MAX		127

/*
 * @GPIO_EXTI_IRQ_INVALID
 * Returned by GPIO_GetExtiIrqNumber() when PinNumber is out of range (above GPIO_PIN_NO_15).
 */
#define GPIO_EXTI_IRQ_INVALID		0xFF

/*
 * @GPIO_PINS_PER_PORT
 * Number of pins on a GPIO port (STM32F446 ports are 16-bit).
 */
#define GPIO_PINS_PER_PORT		16U

/*
 * @GPIO_BSRR_RESET_OFFSET
 * Bit offset of the BRx (reset) half of the BSRR register. Writing 1 to
 * bit (PinNumber + GPIO_BSRR_RESET_OFFSET) resets the pin; writing 1 to
 * bit PinNumber sets it.
 */
#define GPIO_BSRR_RESET_OFFSET		16

/*
 * @GPIO_PORTS_COUNT
 * Number of GPIO ports exposed by the STM32F446 (GPIOA ... GPIOH).
 */
#define GPIO_PORTS_COUNT		8U

/*
 * @GPIO_PINS_ALL
 * Mask that selects all 16 pins of a port. Used instead of the raw literal 0xFFFF
 * so the meaning of the constant is stable and documented.
 */
#define GPIO_PINS_ALL		0xFFFF

/*
 * @GPIO_EXTI_PIN_GROUPS
 * Pin-number boundaries for the EXTI line grouping. Pins 0-4 each have an
 * individual EXTI line, pins 5-9 share EXTI line 5_9, pins 10-15 share
 * EXTI line 10_15. These bounds are used by GPIO_GetExtiIrqNumber().
 */

#define GPIO_EXTI_PIN_MAX_0_4		4U
#define GPIO_EXTI_PIN_MAX_5_9		9U

#define IRQ_NO_WWDG				0
#define IRQ_NO_PVD				1
#define IRQ_NO_TAMP_STAMP		2
#define IRQ_NO_FLASH			4
#define IRQ_NO_RCC				5
#define IRQ_NO_ADC				18
#define IRQ_NO_FMC				48
#define IRQ_NO_SDIO				49
#define IRQ_NO_DCMI				78
#define IRQ_NO_FPU				81
#define IRQ_NO_QUADSPI			92
#define IRQ_NO_HDMI_CEC			93
#define IRQ_NO_SPDIF_RX			94

#define IRQ_NO_EXTI0			6
#define IRQ_NO_EXTI1			7
#define IRQ_NO_EXTI2			8
#define IRQ_NO_EXTI3			9
#define IRQ_NO_EXTI4			10
#define IRQ_NO_EXTI9_5			23
#define IRQ_NO_EXTI15_10		40

#define IRQ_NO_SPI1		35
#define IRQ_NO_SPI2		36
#define IRQ_NO_SPI3		51
#define IRQ_NO_SPI4		84

#define IRQ_NO_I2C1_EV		31
#define IRQ_NO_I2C1_ER		32
#define IRQ_NO_I2C2_EV		33
#define IRQ_NO_I2C2_ER		34
#define IRQ_NO_I2C3_EV		72
#define IRQ_NO_I2C3_ER		73

#define IRQ_NO_USART1		37
#define IRQ_NO_USART2		38
#define IRQ_NO_USART3		39
#define IRQ_NO_UART4		52
#define IRQ_NO_UART5		53
#define IRQ_NO_USART6		71

#define IRQ_NO_CAN1_TX		19
#define IRQ_NO_CAN1_RX0		20
#define IRQ_NO_CAN1_RX1		21
#define IRQ_NO_CAN1_SCE		22
#define IRQ_NO_CAN2_TX		63
#define IRQ_NO_CAN2_RX0		64
#define IRQ_NO_CAN2_RX1		65
#define IRQ_NO_CAN2_SCE		66

#define IRQ_NO_RTC_WKUP			3
#define IRQ_NO_RTC_ALARM		41

#define IRQ_NO_OTG_FS_WKUP			42
#define IRQ_NO_OTG_FS				67
#define IRQ_NO_OTG_HS_EP1_OUT		74
#define IRQ_NO_OTG_HS_EP1_IN		75
#define IRQ_NO_OTG_HS_WKUP			76
#define IRQ_NO_OTG_HS				77

#define IRQ_NO_TIM1_BRK_TIM9			24
#define IRQ_NO_TIM1_UP_TIM10			25
#define IRQ_NO_TIM1_TRG_COM_TIM11		26
#define IRQ_NO_TIM1_CC					27
#define IRQ_NO_TIM2						28
#define IRQ_NO_TIM3						29
#define IRQ_NO_TIM4						30
#define IRQ_NO_TIM5						50
#define IRQ_NO_TIM6_DAC					54
#define IRQ_NO_TIM7						55
#define IRQ_NO_TIM8_BRK_TIM12			43
#define IRQ_NO_TIM8_UP_TIM13			44
#define IRQ_NO_TIM8_TRG_COM_TIM14		45
#define IRQ_NO_TIM8_CC					46

#define IRQ_NO_DMA1_STREAM0		11
#define IRQ_NO_DMA1_STREAM1		12
#define IRQ_NO_DMA1_STREAM2		13
#define IRQ_NO_DMA1_STREAM3		14
#define IRQ_NO_DMA1_STREAM4		15
#define IRQ_NO_DMA1_STREAM5		16
#define IRQ_NO_DMA1_STREAM6		17
#define IRQ_NO_DMA1_STREAM7		47
#define IRQ_NO_DMA2_STREAM0		56
#define IRQ_NO_DMA2_STREAM1		57
#define IRQ_NO_DMA2_STREAM2		58
#define IRQ_NO_DMA2_STREAM3		59
#define IRQ_NO_DMA2_STREAM4		60
#define IRQ_NO_DMA2_STREAM5		68
#define IRQ_NO_DMA2_STREAM6		69
#define IRQ_NO_DMA2_STREAM7		70

#define IRQ_NO_SAI1		87
#define IRQ_NO_SAI2		91

#define IRQ_NO_FMPI2C1_EV		95
#define IRQ_NO_FMPI2C1_ER		96

/*
 * @NVIC_IRQ_PRIORITIES
 * macros for all the possible priority levels
 */

#define NVIC_IRQ_PRI0		0
#define NVIC_IRQ_PRI15		15

/*
 * @GENERIC_VALUES
 * some generic macros
 */

#define ENABLE				1
#define DISABLE				0
#define SET					1
#define RESET				0
#define GPIO_PIN_SET		SET
#define GPIO_PIN_RESET		RESET
#define FLAG_SET			SET
#define FLAG_RESET			RESET

/*************************** Bit position definitions of SPI peripheral ***************************/

/*
 * @SPI_CR1_BITS
 * Bit position definitions SPI_CR1
 */

#define SPI_CR1_CPHA			0
#define SPI_CR1_CPOL			1
#define SPI_CR1_MSTR			2
#define SPI_CR1_BR				3
#define SPI_CR1_SPE				6
#define SPI_CR1_LSBFIRST		7
#define SPI_CR1_SSI				8
#define SPI_CR1_SSM				9
#define SPI_CR1_RXONLY			10
#define SPI_CR1_DFF				11
#define SPI_CR1_CRCNEXT			12
#define SPI_CR1_CRCEN			13
#define SPI_CR1_BIDIOE			14
#define SPI_CR1_BIDIMODE		15

/*
 * @SPI_CR2_BITS
 * Bit position definitions SPI_CR2
 */

#define SPI_CR2_RXDMAEN		0
#define SPI_CR2_TXDMAEN		1
#define SPI_CR2_SSOE		2
#define SPI_CR2_FRF			4
#define SPI_CR2_ERRIE		5
#define SPI_CR2_RXNEIE		6
#define SPI_CR2_TXEIE		7

/*
 * @SPI_SR_BITS
 * Bit position definitions SPI_SR
 */

#define SPI_SR_RXNE			0
#define SPI_SR_TXE			1
#define SPI_SR_CHSIDE		2
#define SPI_SR_UDR			3
#define SPI_SR_CRCERR		4
#define SPI_SR_MODF			5
#define SPI_SR_OVR			6
#define SPI_SR_BSY			7
#define SPI_SR_FRE			8

/*
 * @SPI_I2SCFGR_BITS
 * Bit position definitions SPI_I2SCFGR
 */

#define SPI_I2SCFGR_I2SMOD		11

/*************************** Bit position definitions of I2C peripheral ***************************/

/*
 * @I2C_CR1_BITS
 * Bit position definitions I2C_CR1
 */

#define I2C_CR1_PE				0
#define I2C_CR1_NOSTRETCH		7
#define I2C_CR1_START			8
#define I2C_CR1_STOP			9
#define I2C_CR1_ACK				10
#define I2C_CR1_SWRST			15

/*
 * @I2C_CR2_BITS
 * Bit position definitions I2C_CR2
 */

#define I2C_CR2_FREQ		0
#define I2C_CR2_ITERREN		8
#define I2C_CR2_ITEVTEN		9
#define I2C_CR2_ITBUFEN		10
#define I2C_CR2_DMAEN		11

/*
 * @I2C_OAR1_BITS
 * Bit position definitions I2C_OAR1
 */

#define I2C_OAR1_ADD0			0
#define I2C_OAR1_ADD71			1
#define I2C_OAR1_ADD98			8
#define I2C_OAR1_RESERVED14		14
#define I2C_OAR1_ADDMODE		15

/*
 * @I2C_SR1_BITS
 * Bit position definitions I2C_SR1
 */

#define I2C_SR1_SB			0
#define I2C_SR1_ADDR		1
#define I2C_SR1_BTF			2
#define I2C_SR1_ADD10		3
#define I2C_SR1_STOPF		4
#define I2C_SR1_RXNE		6
#define I2C_SR1_TXE			7
#define I2C_SR1_BERR		8
#define I2C_SR1_ARLO		9
#define I2C_SR1_AF			10
#define I2C_SR1_OVR			11
#define I2C_SR1_TIMEOUT		14

/*************************** Bit position definitions of PWR peripheral ***************************/

/*
 * @PWR_CR_BITS
 * Bit position definitions PWR_CR
 */
#define PWR_CR_LPDS			0
#define PWR_CR_PDDS			1
#define PWR_CR_CWUF			2
#define PWR_CR_CSBF			3
#define PWR_CR_PVDE			4
#define PWR_CR_PLS			5
#define PWR_CR_PLS_0		5
#define PWR_CR_PLS_1		6
#define PWR_CR_PLS_2		7
#define PWR_CR_FPDS			9

/*
 * @PWR_CSR_BITS
 * Bit position definitions PWR_CSR
 */
#define PWR_CSR_WUF			0
#define PWR_CSR_SBF			1
#define PWR_CSR_PVDO		2
#define PWR_CSR_EWUP1		8
#define PWR_CSR_BRE			9

/* PLS values: voltage level for PVD */
#define PWR_PLS_LEV0		0
#define PWR_PLS_LEV1		1
#define PWR_PLS_LEV2		2
#define PWR_PLS_LEV3		3
#define PWR_PLS_LEV4		4
#define PWR_PLS_LEV5		5
#define PWR_PLS_LEV6		6
#define PWR_PLS_LEV7		7
/*
 * @I2C_SR2_BITS
 * Bit position definitions I2C_SR2
 */

#define I2C_SR2_MSL			0
#define I2C_SR2_BUSY		1
#define I2C_SR2_TRA			2
#define I2C_SR2_GENCALL		4
#define I2C_SR2_DUALF		7

/*
 * @I2C_CCR_BITS
 * Bit position definitions I2C_CCR
 */

#define I2C_CCR_CCR			0
#define I2C_CCR_DUTY		14
#define I2C_CCR_FS			15

/************************** Bit position definitions of USART peripheral **************************/

/*
 * @USART_CR1_BITS
 * Bit position definitions USART_CR1
 */

#define USART_CR1_SBK			0
#define USART_CR1_RWU			1
#define USART_CR1_RE			2
#define USART_CR1_TE			3
#define USART_CR1_IDLEIE		4
#define USART_CR1_RXNEIE		5
#define USART_CR1_TCIE			6
#define USART_CR1_TXEIE			7
#define USART_CR1_PEIE			8
#define USART_CR1_PS			9
#define USART_CR1_PCE			10
#define USART_CR1_WAKE			11
#define USART_CR1_M				12
#define USART_CR1_UE			13
#define USART_CR1_OVER8			15

/*
 * @USART_CR2_BITS
 * Bit position definitions USART_CR2
 */

#define USART_CR2_ADD		0
#define USART_CR2_LBDL		5
#define USART_CR2_LBDIE		6
#define USART_CR2_LBCL		8
#define USART_CR2_CPHA		9
#define USART_CR2_CPOL		10
#define USART_CR2_STOP		12
#define USART_CR2_LINEN		14

/*
 * @USART_CR3_BITS
 * Bit position definitions USART_CR3
 */

#define USART_CR3_EIE			0
#define USART_CR3_IREN			1
#define USART_CR3_IRLP			2
#define USART_CR3_HDSEL			3
#define USART_CR3_NACK			4
#define USART_CR3_SCEN			5
#define USART_CR3_DMAR			6
#define USART_CR3_DMAT			7
#define USART_CR3_RTSE			8
#define USART_CR3_CTSE			9
#define USART_CR3_CTSIE			10
#define USART_CR3_ONEBIT		11

/*
 * @USART_SR_BITS
 * Bit position definitions USART_SR
 */

#define USART_SR_PE			0
#define USART_SR_FE			1
#define USART_SR_NE			2
#define USART_SR_ORE		3
#define USART_SR_IDLE		4
#define USART_SR_RXNE		5
#define USART_SR_TC			6
#define USART_SR_TXE		7
#define USART_SR_LBD		8
#define USART_SR_CTS		9

/*
 * @USART_BRR_BITS
 * Bit position definitions USART_BRR
 */

#define USART_BRR_DIV_MANTISSA		4

/*
 * @USART_GTPR_BITS
 * Bit position definitions USART_GTPR
 */

#define USART_GTPR_GT		0
#define USART_GTPR_PSC		8

/*************************** Bit position definitions of TIM peripheral ***************************/

/*
 * @TIM_CR1_BITS
 * Bit position definitions TIM_CR1
 */

#define TIM_CR1_CEN			0
#define TIM_CR1_DIR			4
#define TIM_CR1_CMS			5
#define TIM_CR1_ARPE		7
#define TIM_CR1_CKD			8

/*
 * @TIM_DIER_BITS
 * Bit position definitions TIM_DIER
 */

#define TIM_DIER_UIE		0
#define TIM_DIER_CC1IE		1
#define TIM_DIER_CC2IE		2
#define TIM_DIER_CC3IE		3
#define TIM_DIER_CC4IE		4
#define TIM_DIER_TIE		6
#define TIM_DIER_UDE		8
#define TIM_DIER_CC1DE		9
#define TIM_DIER_CC2DE		10
#define TIM_DIER_CC3DE		11
#define TIM_DIER_CC4DE		12
#define TIM_DIER_TDE		13

/*
 * @TIM_SR_BITS
 * Bit position definitions TIM_SR
 */

#define TIM_SR_UIF			0
#define TIM_SR_CC1IF		1
#define TIM_SR_CC2IF		2
#define TIM_SR_CC3IF		3
#define TIM_SR_CC4IF		4

/*
 * @TIM_SMCR_BITS
 * Bit position definitions TIM_SMCR
 */

#define TIM_SMCR_SMS		0

/*
 * @TIM_EGR_BITS
 * Bit position definitions TIM_EGR
 */

#define TIM_EGR_UG		0

/* @TIM_BDTR_BITS
 * Bit position definitions TIM_BDTR (break and dead-time register)
 */

#define TIM_BDTR_DTG		0
#define TIM_BDTR_BKE		12
#define TIM_BDTR_AOE		14
#define TIM_BDTR_MOE		15
/****************** Bit position definitions of GPIO_BSRR / GPIO_BRR / GPIO_LCKR ******************/

/* @GPIO_BSRR_BITS
 * Bit position definitions GPIO_BSRR (atomic set/reset, bits 0:15 set, 16:31 reset)
 */
#define GPIO_BSRR_BS(x)		(1U << (x)) /* x = 0..15, set pin x */
#define GPIO_BSRR_BR(x)		(1U << (16 + (x))) /* x = 0..15, reset pin x */

/* @GPIO_BRR_BITS
 * Bit position definitions GPIO_BRR (reset only, bits 0:15)
 */
#define GPIO_BRR_BR(x)		(1U << (x)) /* x = 0..15, reset pin x */

/* @GPIO_LCKR_BITS
 * Bit position definitions GPIO_LCKR (lock configuration, bits 0:15 lock, bit 16 lock key)
 */
#define GPIO_LCKR_LCK(x)		(1U << (x)) /* x = 0..15, lock pin x */
#define GPIO_LCKR_LCKK			16 /* lock key */

/*************************** Bit position definitions of RCC_CFGR (MCO) ***************************/

/* @RCC_CFGR_MCO_BITS
 * MCO1 (pin PA8) source and prescaler
 */
#define RCC_CFGR_MCO1			21
#define RCC_CFGR_MCO1PRE		24
#define RCC_CFGR_MCO2			30
#define RCC_CFGR_MCO2PRE		27

#define RCC_MCO1SOURCE_HSI		0
#define RCC_MCO1SOURCE_LSE		1
#define RCC_MCO1SOURCE_HSE		2
#define RCC_MCO1SOURCE_PLL		3

#define RCC_MCO2SOURCE_SYSCLK		0
#define RCC_MCO2SOURCE_PLLI2S		1
#define RCC_MCO2SOURCE_HSE			2
#define RCC_MCO2SOURCE_PLL			3

#define RCC_MCO_PRE_DIV1		0
#define RCC_MCO_PRE_DIV2		1
#define RCC_MCO_PRE_DIV3		2
#define RCC_MCO_PRE_DIV4		3
#define RCC_MCO_PRE_DIV5		4

/********************* Bit position definitions of RCC_CIR (clock interrupt) **********************/

/* @RCC_CIR_BITS
 * Clock interrupt enable / status / clear bits
 */
#define RCC_CIR_LSIRDYIE		0
#define RCC_CIR_LSERDYIE		1
#define RCC_CIR_HSIRDYIE		2
#define RCC_CIR_HSERDYIE		3
#define RCC_CIR_PLLRDYIE		4
#define RCC_CIR_CSSIE			7
#define RCC_CIR_CSSF			13
#define RCC_CIR_LSIRDYC			16
#define RCC_CIR_LSERDYC			17
#define RCC_CIR_HSIRDYC			18
#define RCC_CIR_HSERDYC			19
#define RCC_CIR_PLLRDYC			20
#define RCC_CIR_CSSC			23

/********************** Bit position definitions of I2C_FLTR (noise filters) **********************/

/* @I2C_FLTR_BITS
 * Analog / digital noise filter control
 */
#define I2C_FLTR_DNF		0
#define I2C_FLTR_ANOFF		4

/**************** Bit position definitions of TIM_CCMR / CCER (capture / compare) *****************/

/* @TIM_CCMR1_BITS
 * Capture/Compare mode register 1 (channels 1-2)
 */
#define TIM_CCMR1_CC1S		0
#define TIM_CCMR1_OC1FE		2
#define TIM_CCMR1_OC1PE		3
#define TIM_CCMR1_OC1M		4
#define TIM_CCMR1_OC1CE		7
#define TIM_CCMR1_CC2S		8
#define TIM_CCMR1_OC2FE		10
#define TIM_CCMR1_OC2PE		11
#define TIM_CCMR1_OC2M		12
#define TIM_CCMR1_OC2CE		15

/*
 * @TIM_CCMR1_IC_BITS
 * Input capture field positions of CCMR1, same offsets as the output compare fields
 */

#define TIM_CCMR1_IC1PSC		2
#define TIM_CCMR1_IC1F			4
#define TIM_CCMR1_IC2PSC		10
#define TIM_CCMR1_IC2F			12

/* @TIM_CCMR2_BITS
 * Capture/Compare mode register 2 (channels 3-4)
 */
#define TIM_CCMR2_CC3S		0
#define TIM_CCMR2_OC3FE		2
#define TIM_CCMR2_OC3PE		3
#define TIM_CCMR2_OC3M		4
#define TIM_CCMR2_OC3CE		7
#define TIM_CCMR2_CC4S		8
#define TIM_CCMR2_OC4FE		10
#define TIM_CCMR2_OC4PE		11
#define TIM_CCMR2_OC4M		12
#define TIM_CCMR2_OC4CE		15

/*
 * @TIM_CCMR2_IC_BITS
 * Input capture field positions of CCMR2, same offsets as the output compare fields
 */

#define TIM_CCMR2_IC3PSC		2
#define TIM_CCMR2_IC3F			4
#define TIM_CCMR2_IC4PSC		10
#define TIM_CCMR2_IC4F			12

/* @TIM_CCER_BITS
 * Capture/Compare enable register
 */
#define TIM_CCER_CC1E		0
#define TIM_CCER_CC1P		1
#define TIM_CCER_CC1NE		2
#define TIM_CCER_CC1NP		3
#define TIM_CCER_CC2E		4
#define TIM_CCER_CC2P		5
#define TIM_CCER_CC2NE		6
#define TIM_CCER_CC2NP		7
#define TIM_CCER_CC3E		8
#define TIM_CCER_CC3P		9
#define TIM_CCER_CC3NE		10
#define TIM_CCER_CC3NP		11
#define TIM_CCER_CC4E		12
#define TIM_CCER_CC4P		13
#define TIM_CCER_CC4NP		15

/*************************** Bit position definitions of ADC peripheral ***************************/

/*
 * @ADC_SR_BITS
 * Bit position definitions ADC_SR
 */

#define ADC_SR_AWD			0
#define ADC_SR_EOC			1
#define ADC_SR_JEOC			2
#define ADC_SR_JSTRT		3
#define ADC_SR_STRT			4
#define ADC_SR_OVR			5

/*
 * @ADC_CR1_BITS
 * Bit position definitions ADC_CR1
 */

#define ADC_CR1_AWDCH		0
#define ADC_CR1_EOCIE		5
#define ADC_CR1_AWDIE		6
#define ADC_CR1_JEOCIE		7
#define ADC_CR1_OVRIE		26
#define ADC_CR1_SCAN		8
#define ADC_CR1_AWDSGL		9
#define ADC_CR1_JAWDEN		22
#define ADC_CR1_AWDEN		23
#define ADC_CR1_RES			24

/*
 * @ADC_CR2_BITS
 * Bit position definitions ADC_CR2
 */

#define ADC_CR2_ADON			0
#define ADC_CR2_CONT			1
#define ADC_CR2_DMA				8
#define ADC_CR2_DDS				9
#define ADC_CR2_ALIGN			11
#define ADC_CR2_JSWSTART		22
#define ADC_CR2_EXTSEL			24
#define ADC_CR2_EXTEN			28
#define ADC_CR2_SWSTART			30

/*
 * @ADC_SQR1_BITS
 * Bit position definitions ADC_SQR1
 */

#define ADC_SQR1_L		20

/*
 * @ADC_SQR3_BITS
 * Bit position definitions ADC_SQR3
 */

#define ADC_SQR3_SQ1		0

/*
 * @ADC_JSQR_BITS
 * Bit position definitions ADC_JSQR
 */

#define ADC_JSQR_JL		20

/*
 * @ADC_CCR_BITS
 * Bit position definitions ADC_CCR (common control register)
 */

#define ADC_CCR_MULTI		0
#define ADC_CCR_DELAY		8
#define ADC_CCR_DMA			14
#define ADC_CCR_ADCPRE		16
#define ADC_CCR_TSVREFE		23

/*************************** Bit position definitions of DMA peripheral ***************************/

/*
 * @DMA_SXCR_BITS
 * Bit position definitions DMA_SxCR
 */

#define DMA_SXCR_EN			0
#define DMA_SXCR_DMEIE		1
#define DMA_SXCR_TEIE		2
#define DMA_SXCR_HTIE		3
#define DMA_SXCR_TCIE		4
#define DMA_SXCR_DIR		6
#define DMA_SXCR_CIRC		8
#define DMA_SXCR_MINC		9
#define DMA_SXCR_PINC		10
#define DMA_SXCR_PSIZE		11
#define DMA_SXCR_MSIZE		13
#define DMA_SXCR_PL			16
#define DMA_SXCR_PBURST		21
#define DMA_SXCR_MBURST		23
#define DMA_SXCR_CHSEL		25

/*
 * @DMA_SXFCR_BITS
 * Bit position definitions DMA_SxFCR
 */

#define DMA_SXFCR_FTH		0
#define DMA_SXFCR_DMDIS		2
#define DMA_SXFCR_FEIE		7

/*
 * @SCB_SCR_BITS
 * Bit position definitions SCB_SCR, the Cortex-M4 System Control Register
 */

#define SCB_SCR_SLEEPONEXIT		1
#define SCB_SCR_SLEEPDEEP		2

/*
 * SCB_SCR sits in the System Control Space of the core, not in a peripheral, so its address
 * and accessor belong here next to the positions above and not in the driver that writes it.
 */

#define SCB_SCR_ADDR		0xE000ED10U

/*********************************************************************
 * @fn                scb_scr
 *
 * @brief             Returns a pointer to the Cortex-M4 System Control
 *                    Register (SCB->SCR), which holds SLEEPONEXIT and
 *                    SLEEPDEEP. Pass it to PeripheralEnable or ClearBits with
 *                    SCB_SCR_SLEEPONEXIT or SCB_SCR_SLEEPDEEP.
 *
 * @return            Pointer to scb_scr()
 */
static inline __vo uint32_t* scb_scr(void)
{
	return (__vo uint32_t *)SCB_SCR_ADDR;
}

/*
 * @SCB_CPACR_BITS
 * Bit position definitions SCB_CPACR, the Cortex-M4 Coprocessor Access Control Register
 */

#define SCB_CPACR_CP10			20
#define SCB_CPACR_CP11			22
#define SCB_CPACR_FPU_MASK		(0x0FU << SCB_CPACR_CP10)

/*
 * SCB_CPACR sits in the System Control Space of the core, like SCB_SCR, so its address
 * and accessor live beside the bit positions rather than inside a peripheral driver.
 */

#define SCB_CPACR_ADDR		0xE000ED88U

/*********************************************************************
 * @fn                scb_cpacr
 *
 * @brief             Returns a pointer to the Cortex-M4 Coprocessor
 *                    Access Control Register (SCB->CPACR), which grants
 *                    access to CP10 and CP11 for the FPU.
 *
 * @return            Pointer to scb_cpacr()
 */
static inline __vo uint32_t* scb_cpacr(void)
{
	return (__vo uint32_t *)SCB_CPACR_ADDR;
}

/*************************** Bit position definitions of CRC peripheral ***************************/

/*
 * @CRC_CR_BITS
 * Bit position definitions CRC_CR
 */

#define CRC_CR_RESET		0
#define CRC_CR_POLYSIZE		3
#define CRC_CR_REV_IN		5
#define CRC_CR_REV_OUT		8

/*
 * Driver headers, pulled in here so an application only includes stm32f446xx.h
 */

#include "stm32f446xx_gpio_driver.h"
#include "stm32f446xx_spi_driver.h"
#include "stm32f446xx_i2c_driver.h"
#include "stm32f446xx_usart_driver.h"
#include "stm32f446xx_rcc_driver.h"
#include "stm32f446xx_common_driver.h"
#include "stm32f446xx_tim_driver.h"
#include "stm32f446xx_adc_driver.h"
#include "stm32f446xx_dma_driver.h"
#include "stm32f446xx_pwr_driver.h"
#include "stm32f446xx_crc_driver.h"

#endif /* INC_STM32F446XX_H_ */
