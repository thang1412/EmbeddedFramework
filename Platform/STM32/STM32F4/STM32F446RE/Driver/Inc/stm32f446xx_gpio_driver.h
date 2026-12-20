/**
 * @file    stm32f446xx_gpio_driver.h
 * @brief   STM32F446RE GPIO driver interface.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_GPIO_DRIVER_H_
#define INC_STM32F446XX_GPIO_DRIVER_H_

#include "stm32f446xx.h"

/*
 * @GPIO_PIN_NUMBERS
 * GPIO pin numbers
 */

#define GPIO_PIN_NO_0		0
#define GPIO_PIN_NO_1		1
#define GPIO_PIN_NO_2		2
#define GPIO_PIN_NO_3		3
#define GPIO_PIN_NO_4		4
#define GPIO_PIN_NO_5		5
#define GPIO_PIN_NO_6		6
#define GPIO_PIN_NO_7		7
#define GPIO_PIN_NO_8		8
#define GPIO_PIN_NO_9		9
#define GPIO_PIN_NO_10		10
#define GPIO_PIN_NO_11		11
#define GPIO_PIN_NO_12		12
#define GPIO_PIN_NO_13		13
#define GPIO_PIN_NO_14		14
#define GPIO_PIN_NO_15		15

/*
 * @GPIO_PIN_MODES
 * GPIO pin possible modes: 0-3 program MODER directly, 4-6 select an EXTI edge and leave the
 * pin an input
 */

#define GPIO_MODE_IN			0
#define GPIO_MODE_OUT			1
#define GPIO_MODE_ALTFN			2
#define GPIO_MODE_ANALOG		3
#define GPIO_MODE_IT_FT			4
#define GPIO_MODE_IT_RT			5
#define GPIO_MODE_IT_RFT		6

/*
 * @GPIO_OP_TYPES
 * GPIO pin possible output types
 */

#define GPIO_OP_TYPE_PP		0
#define GPIO_OP_TYPE_OD		1

/*
 * @GPIO_PIN_SPEED
 * GPIO pin possible output speeds
 */

#define GPIO_SPEED_LOW			0
#define GPIO_SPEED_MEDIUM		1
#define GPIO_SPEED_FAST			2
#define GPIO_SPEED_HIGH			3

/*
 * @GPIO_PIN_PULL_TYPES
 * GPIO pin pull up AND pull down configuration macros
 */

#define GPIO_NO_PUPD		0
#define GPIO_PIN_PU			1
#define GPIO_PIN_PD			2

/*
 * @GPIO_EXTI_TRIGGER
 * EXTI trigger edge selection for GPIO_EXTISetTrigger()
 */

#define GPIO_EXTI_TRIGGER_RISING				0
#define GPIO_EXTI_TRIGGER_FALLING				1
#define GPIO_EXTI_TRIGGER_RISING_FALLING		2

/*
 * @GPIO_PIN_STATE
 * GPIO pin output/input state (already defined in stm32f446xx.h as GPIO_PIN_RESET / GPIO_PIN_SET)
 */

typedef uint8_t GPIO_PinState_t;
/*
 * @GPIO_IRQ_CALLBACK
 * Per-pin interrupt callback type
 */

typedef void (*GPIO_IRQCallback_t)(void *user_context, uint8_t pin_number);

/*
 * This is a Configuration structure for a GPIO pin
 */
typedef struct
{
	uint8_t	pin_number;						// Possible values from @GPIO_PIN_NUMBERS
	uint8_t	mode;							// Possible values from @GPIO_PIN_MODES
	uint8_t	speed;							// Possible values from @GPIO_PIN_SPEED
	uint8_t	pull;							// Possible values from @GPIO_PIN_PULL_TYPES
	uint8_t	output_type;					// Possible values from @GPIO_OP_TYPES
	uint8_t	alternate_function;				// Alternate function number (0-15) for GPIO_MODE_ALTFN
}GPIO_PinConfig_t;

/*
 * This is a Handle structure for a GPIO pin
 */
typedef struct
{
	GPIO_RegDef_t		*gpio_port;					// GPIO port base address (GPIOA ... GPIOH)
	GPIO_PinConfig_t	pin_config;					// Pin configuration (mode, speed, pull, output type) to apply
	uint8_t				reserved[2];				// explicit tail padding, not used

}GPIO_Handle_t;

/******************************************************************************************
 *									APIs supported by this driver
 *	 For more information about the APIs check the function definitions
******************************************************************************************/

/*
 * Peripheral Clock setup
 */

/*********************************************************************
 * @fn                GPIO_PeripheralClockControl
 *
 * @brief             Enables or disables the clock of the GPIO port in RCC->AHB1ENR. A port
 *                    must be clocked before any of its registers is written. Blocking, no
 *                    interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port (GPIOA ... GPIOH)
 * @param[in]         enable: ENABLE sets the port clock, DISABLE clears it
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if gpio_port is NULL or not
 *                    one of GPIOA ... GPIOH, or enable is neither ENABLE nor DISABLE
 */
Status_t GPIO_PeripheralClockControl(GPIO_RegDef_t *gpio_port, uint8_t enable);

/*
 * Init and De-init
 */

/*********************************************************************
 * @fn                GPIO_Init
 *
 * @brief             Programs MODER, OSPEEDR, PUPDR, OTYPER and (for GPIO_MODE_ALTFN) AFR of
 *                    the pin described by gpio_handle, after enabling the port clock. Each
 *                    field is cleared before it is written, so the other pins of the port
 *                    keep their configuration. Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_handle: handle with gpio_port and the pin_config to apply
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              For GPIO_MODE_IT_FT/RT/RFT the pin stays an input and the EXTI line is
 *                    configured instead: FTSR/RTSR, SYSCFG->EXTICR and EXTI IMR, with the
 *                    SYSCFG clock enabled and any stale EXTI->PR bit cleared first. Nothing is
 *                    configured when gpio_handle or gpio_port is NULL, or when a config value is
 *                    outside its @GPIO group (pin above 15, mode above GPIO_MODE_IT_RFT, speed
 *                    above GPIO_SPEED_HIGH, pull above GPIO_PIN_PD, output type above
 *                    GPIO_OP_TYPE_OD, alternate function above 15).
 */
Status_t GPIO_Init(GPIO_Handle_t *gpio_handle);

/*********************************************************************
 * @fn                GPIO_InitMultiple
 *
 * @brief             Configures several pins of the same port in one call. The port clock is
 *                    enabled once and every config entry is validated before any register is
 *                    written, so either all pins are configured or none is. Each pin is
 *                    programmed with read-modify-write on its own field only, leaving the other
 *                    pins of the port untouched.
 *
 * @param[in]         gpio_port:  base address of the GPIO port (GPIOA ... GPIOH)
 * @param[in]         configs: array of GPIO_PinConfig_t, one per pin to configure
 * @param[in]         count:    number of entries in configs (1 to 16)
 *
 * @return            STATUS_OK when all pins configured, STATUS_INVALID_PARAM on any invalid input
 *
 * @Note              NULL gpio_port / configs, count == 0, count > 16 or any out-of-range config
 *                    value returns STATUS_INVALID_PARAM and configures nothing.
 */

Status_t GPIO_InitMultiple(GPIO_RegDef_t *gpio_port, const GPIO_PinConfig_t *configs, uint8_t count);

/*********************************************************************
 * @fn                GPIO_DeInit
 *
 * @brief             Resets every register of the port through the RCC->AHB1RSTR bit of that
 *                    port: the bit is set and cleared again, which returns all pins to their
 *                    reset state. Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port (GPIOA ... GPIOH)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if gpio_port is NULL or is not one
 *                    of GPIOA ... GPIOH
 *
 * @Note              The port clock is not disabled by this function. A base address that is not
 *                    one of GPIOA ... GPIOH has no reset bit, so nothing is reset.
 */
Status_t GPIO_DeInit(GPIO_RegDef_t *gpio_port);

/*********************************************************************
 * @fn                GPIO_PinDeInit
 *
 * @brief             Returns one pin to its reset state: mode=input, speed=low,
 *                    pull=none, type=push-pull, AF=0, and disables its EXTI line.
 *
 * @param[in]         gpio_port: base address of the GPIO port
 * @param[in]         pin_number: pin to de-initialize, 0 to 15
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid port or
 *                    pin_number above 15
 *
 * @Note              A NULL port or pin_number above 15 is ignored.
 */
Status_t GPIO_PinDeInit(GPIO_RegDef_t *gpio_port, uint8_t pin_number);

/*********************************************************************
 * @fn                GPIO_DeInitAll
 *
 * @brief             De-initialises every GPIO port (GPIOA ... GPIOH): resets
 *                    each port through RCC->AHB1RSTR and clears its SYSCFG
 *                    EXTICR / EXTI configuration, exactly as GPIO_DeInit does
 *                    for a single port.
 *
 * @return            None
 *
 * @Note              Port clocks are left in whatever state they had before;
 *                    this function only resets the register contents.
 */
void GPIO_DeInitAll(void);

/*
 * Pin configuration
 */

/*********************************************************************
 * @fn                GPIO_PinConfigSet
 *
 * @brief             Writes the complete configuration of one pin: MODER, OSPEEDR, PUPDR,
 *                    OTYPER and (for GPIO_MODE_ALTFN) AFR. This is the only writer of those
 *                    fields, GPIO_Init() and GPIO_InitMultiple() call it once per pin. Each
 *                    field is cleared before it is written, so the other pins of the port
 *                    keep their configuration. Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port
 * @param[in]         pin_config: pin number plus the mode, speed, pull, output type and
 *                    alternate function to apply
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              The port clock is not touched, the caller enables it. For the EXTI modes
 *                    the pin stays an input and FTSR/RTSR, SYSCFG->EXTICR and EXTI IMR are
 *                    configured instead, with the SYSCFG clock enabled and any stale EXTI->PR
 *                    bit cleared first. Nothing is written when gpio_port or pin_config is NULL,
 *                    or when a config value is outside its @GPIO group.
 */
Status_t GPIO_PinConfigSet(GPIO_RegDef_t *gpio_port, const GPIO_PinConfig_t *pin_config);

/*********************************************************************
 * @fn                GPIO_PinConfigGet
 *
 * @brief             Reads back the current configuration of one pin: mode, speed, pull,
 *                    output type and alternate function. Values are written into the fields
 *                    of pin_config; pin_number is preserved.
 *
 * @param[in]         gpio_port: base address of the GPIO port
 * @param[in]         pin_number: pin to read back, 0 to 15
 * @param[out]        pin_config: filled with the current pin configuration
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if gpio_port is invalid or pin_number > 15
 *
 * @Note              A NULL pin_config returns STATUS_INVALID_PARAM and writes nothing.
 */
Status_t GPIO_PinConfigGet(GPIO_RegDef_t *gpio_port, uint8_t pin_number, GPIO_PinConfig_t *pin_config);

/*********************************************************************
 * @fn                GPIO_PinLockMultiple
 *
 * @brief             Locks multiple pins of one port at once using the LCKR register.
 *                    Each bit set in pins locks the corresponding pin in one RM0390
 *                    LCKK sequence with the required read-backs.
 *
 * @param[in]         gpio_port: base address of the GPIO port
 * @param[in]         pins: 16-bit mask, bit n locks pin n; zero is rejected
 *
 * @return            STATUS_OK when all selected locks took effect, STATUS_INVALID_PARAM on
 *                    an invalid port or empty mask, STATUS_ERROR when the lock read-back
 *                    does not confirm LCKK and the selected pin bits
 *
 * @Note              pins above 15 are masked out. A failed hardware lock leaves the
 *                    register locked or partially locked as reported by the read-back.
 */
Status_t GPIO_PinLockMultiple(GPIO_RegDef_t *gpio_port, uint16_t pins);

/*
 * data read and write
 */

/*********************************************************************
 * @fn                GPIO_PortRead
 *
 * @brief             Reads all 16 pins of one GPIO port from IDR and
 *                    returns them as a 16-bit mask (bit x = pin x).
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port
 *
 * @return            16-bit pin states, or 0 on NULL port.
 */
uint16_t GPIO_PortRead(GPIO_RegDef_t *gpio_port);

/*********************************************************************
 * @fn                GPIO_PinRead
 *
 * @brief             Reads one input pin from IDR. Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port that owns the pin
 * @param[in]         pin_number: pin to read, 0 to 15
 *
 * @return            1 when the pin input is high, 0 when it is low or the request is refused
 *                    (NULL port or pin number above 15)
 *
 * @Note              Reads IDR, so it shows what the pin physically sees, not what the driver
 *                    last drove. A NULL port or pin_number above 15 returns 0.
 */
uint8_t GPIO_PinRead(GPIO_RegDef_t *gpio_port, uint8_t pin_number);

/*********************************************************************
 * @fn                GPIO_PortGetOutputState
 *
 * @brief             Returns the whole 16-bit ODR of the port, one bit per pin. Blocking, no
 *                    interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port to read
 *
 * @return            Current output level of all 16 pins of the port, bit n = pin n
 *
 * @Note              A NULL port returns 0.
 */
uint16_t GPIO_PortGetOutputState(GPIO_RegDef_t *gpio_port);

/*********************************************************************
 * @fn                GPIO_PinGetOutputState
 *
 * @brief             Returns the current output state of one pin by reading the matching bit
 *                    of ODR. Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port to read
 * @param[in]         pin_number: pin to read, 0 to 15
 *
 * @return            0 when the pin output is low or the request is refused (NULL port or pin
 *                    number above 15), 1 when high
 *
 * @Note              Reads ODR, not IDR: shows what the driver drove, not what the pin
 *                    physically sees. A NULL port or a pin number above 15 returns 0.
 */
uint8_t GPIO_PinGetOutputState(GPIO_RegDef_t *gpio_port, uint8_t pin_number);

/*********************************************************************
 * @fn                GPIO_PortWrite
 *
 * @brief             Writes all 16 pins of one GPIO port to ODR.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port
 * @param[in]         value: 16-bit mask, bit x sets pin x
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid port
 */
Status_t GPIO_PortWrite(GPIO_RegDef_t *gpio_port, uint16_t value);

/*********************************************************************
 * @fn                GPIO_PinSetBatch
 *
 * @brief             Sets one or more pins atomically through BSRR.
 *                    Each set bit of mask sets the corresponding pin.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port
 * @param[in]         mask: 16-bit mask, bit x sets pin x
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid port.
 */
Status_t GPIO_PinSetBatch(GPIO_RegDef_t *gpio_port, uint16_t mask);

/*********************************************************************
 * @fn                GPIO_PinResetBatch
 *
 * @brief             Resets one or more pins atomically through BSRR.
 *                    Each set bit of mask resets the corresponding pin.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port
 * @param[in]         mask: 16-bit mask, bit x resets pin x
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid port.
 */
Status_t GPIO_PinResetBatch(GPIO_RegDef_t *gpio_port, uint16_t mask);

/*********************************************************************
 * @fn                GPIO_PinWrite
 *
 * @brief             Writes one pin of one GPIO port to the requested state.
 *                    Sets or clears exactly one bit of BSRR, so the write
 *                    is atomic and never touches any other pin of the port.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port
 * @param[in]         pin_number: pin to write, 0 to 15
 * @param[in]         pin_state: GPIO_PIN_SET or GPIO_PIN_RESET
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid port, pin
 *                    above 15, or pin_state other than GPIO_PIN_SET/GPIO_PIN_RESET.
 *
 * @Note              This is
 *                    the single-pin counterpart of GPIO_PinSetBatch /
 *                    GPIO_PinResetBatch, which take a multi-pin mask.
 */
Status_t GPIO_PinWrite(GPIO_RegDef_t *gpio_port, uint8_t pin_number, uint8_t pin_state);

/*********************************************************************
 * @fn                GPIO_PinToggle
 *
 * @brief             Toggles one pin through a read-modify-write of ODR.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port
 * @param[in]         pin_number: pin to toggle, 0 to 15
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid port or
 *                    pin_number above 15.
 *
 * @Note              BSRR cannot toggle, so ODR is read-modify-written. This is the single-pin
 *                    counterpart of GPIO_PinToggleMask, which takes a multi-pin mask.
 */
Status_t GPIO_PinToggle(GPIO_RegDef_t *gpio_port, uint8_t pin_number);

/*********************************************************************
 * @fn                GPIO_PinToggleMask
 *
 * @brief             Toggles one or more pins with one read-modify-write of ODR. Each set bit
 *                    of mask inverts the corresponding pin. Blocking, no interrupt involvement.
 *
 * @param[in]         gpio_port: base address of the GPIO port
 * @param[in]         mask: 16-bit mask, bit x toggles pin x (GPIO_PINS_ALL toggles the port)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL port
 *
 * @Note              BSRR cannot toggle, so the whole ODR is read-modify-written: only the bits
 *                    of mask change and the rest of the port keeps its state.
 */
Status_t GPIO_PinToggleMask(GPIO_RegDef_t *gpio_port, uint16_t mask);

/*
 * EXTI and IRQ handling
 */

/*********************************************************************
 * @fn                GPIO_EXTILineConfig
 *
 * @brief             Connects one GPIO pin to its EXTI line through the
 *                    SYSCFG->EXTICR register. This is required before any
 *                    external interrupt on that line can fire: GPIO_Init()
 *                    does this internally for GPIO_MODE_IT_* pins, but this
 *                    function lets the application map a line independently
 *                    (for example when the pin mode was set some other way).
 *                    Enables the SYSCFG clock, writes the port code into the
 *                    matching 4-bit field of EXTICR[exti_reg], and clears any
 *                    stale pending bit on that line. Blocking.
 *
 * @param[in]         gpio_port: base address of the GPIO port that owns the pin
 * @param[in]         pin_number: pin number, 0 to 15
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid port or
 *                    pin number above 15.
 *
 * @Note              After calling this, use GPIO_EXTISetTrigger() to select
 *                    the edge and EXTI->IMR / NVIC to unmask the interrupt.
 */
Status_t GPIO_EXTILineConfig(GPIO_RegDef_t *gpio_port, uint8_t pin_number);

/*********************************************************************
 * @fn                GPIO_EXTISetTrigger
 *
 * @brief             Sets the EXTI trigger edge for one pin (rising, falling, or both).
 *                    Does not touch the GPIO mode or NVIC. Use this to change edge
 *                    sensitivity without re-running GPIO_Init().
 *
 * @param[in]         pin_number: EXTI line / pin number, 0 to 15
 * @param[in]         trigger: one of GPIO_EXTI_TRIGGER_RISING / FALLING / RISING_FALLING
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if pin_number > 15
 *
 * @Note              pin_number above 15 returns STATUS_INVALID_PARAM and changes nothing.
 */
Status_t GPIO_EXTISetTrigger(uint8_t pin_number, uint8_t trigger);

/*********************************************************************
 * @fn                GPIO_GetITTrigger
 *
 * @brief             Reads back the EXTI trigger edge configured for one pin.
 *                    Complements GPIO_EXTISetTrigger(): tells whether the line
 *                    is set to rising, falling, or both edges.
 *
 * @param[in]         pin_number: EXTI line / pin number, 0 to 15
 * @param[out]        trigger: filled with one of GPIO_EXTI_TRIGGER_*
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if pin_number > 15,
 *                    trigger is NULL, or no trigger edge is enabled
 *
 * @Note              Returns STATUS_ERROR when neither rising nor falling is
 *                    enabled on that line (no trigger configured).
 */
Status_t GPIO_GetITTrigger(uint8_t pin_number, uint8_t *trigger);

/*********************************************************************
 * @fn                GPIO_EventPinEnable
 *
 * @brief             Sets the event mask bit (EMR) of one EXTI line so that an
 *                    edge event generates an event request (no NVIC interrupt).
 *                    Use together with GPIO_EXTISetTrigger() to choose the edge.
 *
 * @param[in]         pin_number: EXTI line, 0 to 15
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input.
 */
Status_t GPIO_EventPinEnable(uint8_t pin_number);

/*********************************************************************
 * @fn                GPIO_EventPinDisable
 *
 * @brief             Clears the event mask bit (EMR) of one EXTI line.
 *
 * @param[in]         pin_number: EXTI line, 0 to 15
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input.
 */
Status_t GPIO_EventPinDisable(uint8_t pin_number);

/*********************************************************************
 * @fn                GPIO_SWIERTrigger
 *
 * @brief             Sets the SWIER bit of one EXTI line, generating a software
 *                    interrupt/event on that line. Useful for testing or for
 *                    software-triggered external interrupts.
 *
 * @param[in]         pin_number: EXTI line, 0 to 15
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input.
 */
Status_t GPIO_SWIERTrigger(uint8_t pin_number);

/*********************************************************************
 * @fn                GPIO_IRQHandling
 *
 * @brief             Acknowledges the pending edge of one EXTI line by writing the matching
 *                    bit of EXTI->PR. Called from the application ISR, so it must stay short.
 *
 * @param[in]         pin_number: EXTI line to clear, 0 to 15
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on pin_number above 15
 *
 * @Note              PR is cleared by writing 1, not by writing 0. A pin_number above 15 is
 *                    ignored, and a line that is not pending reports nothing: its callback is
 *                    not invoked.
 */
Status_t GPIO_IRQHandling(uint8_t pin_number);

/*********************************************************************
 * @fn                GPIO_IRQCallback
 *
 * @brief             Weak callback invoked from GPIO_IRQHandling after the pending EXTI bit
 *                    is cleared. Override in the application to handle pin interrupts without
 *                    touching the driver source.
 *
 * @param[in]         pin_number: EXTI line that triggered, 0 to 15
 *
 * @return            None
 *
 * @Note              Weak symbol: the application may define its own GPIO_IRQCallback to
 *                    replace this no-op body.
 */
__weak void GPIO_IRQCallback(uint8_t pin_number);

/*********************************************************************
 * @fn                GPIO_RegisterIRQCallback
 *
 * @brief             Registers a per-pin interrupt callback with its user context.
 *                    When GPIO_IRQHandling runs, it calls this callback instead of the
 *                    weak GPIO_IRQCallback. Pass NULL to fall back to the weak default.
 *                    The callback runs in ISR context and must be short and ISR-safe.
 *
 * @param[in]         pin_number: EXTI line, 0 to 15
 * @param[in]         callback: callback function, or NULL to use the weak default
 * @param[in]         user_context: opaque context passed first to callback
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid pin number
 *
 * @Note              The callback table is shared by the MCU-wide EXTI lines and is
 *                    updated under the common critical section.
 */
Status_t GPIO_RegisterIRQCallback(uint8_t pin_number, GPIO_IRQCallback_t callback,
	void *user_context);

/*
 * Status queries
 */

/*********************************************************************
 * @fn                GPIO_IRQGetPending
 *
 * @brief             Returns a 16-bit mask of all EXTI lines that currently have a pending
 *                    edge (bit set in EXTI->PR). Useful inside shared EXTI IRQ handlers
 *                    (EXTI5..9, EXTI10..15) to find which pin(s) actually triggered.
 *
 * @return            16-bit mask, bit n set when EXTI line n has a pending edge
 *
 * @Note              Purely a read of EXTI->PR; no register is modified.
 */
uint16_t GPIO_IRQGetPending(void);

/*********************************************************************
 * @fn                GPIO_IsPinLocked
 *
 * @brief             Reports whether the port lock is active (LCKR.LCKK == 1).
 *
 * @param[in]         gpio_port: base address of the GPIO port
 *
 * @return            1 when the lock is active, 0 otherwise / on NULL port
 */
uint8_t GPIO_IsPinLocked(GPIO_RegDef_t *gpio_port);

/*********************************************************************
 * @fn                GPIO_IsClockEnabled
 *
 * @brief             Reports whether the peripheral clock of one GPIO port is
 *                    currently enabled in RCC->AHB1ENR.
 *
 * @param[in]         gpio_port: base address of the GPIO port (GPIOA ... GPIOH)
 *
 * @return            1 when the port clock is enabled, 0 otherwise / on NULL port
 */
uint8_t GPIO_IsClockEnabled(GPIO_RegDef_t *gpio_port);

/*********************************************************************
 * @fn                GPIO_GetExtiIrqNumber
 *
 * @brief             Maps a GPIO pin number (0-15) to its NVIC IRQ number
 *                    (EXTI0 → IRQ6, EXTI1 → IRQ7, …, EXTI15 → IRQ40).
 *
 * @param[in]         pin_number: pin number, 0 to 15
 *
 * @return            NVIC IRQ number, or 0xFF on invalid input.
 */
uint8_t GPIO_GetExtiIrqNumber(uint8_t pin_number);

#endif /* INC_STM32F446XX_GPIO_DRIVER_H_ */
