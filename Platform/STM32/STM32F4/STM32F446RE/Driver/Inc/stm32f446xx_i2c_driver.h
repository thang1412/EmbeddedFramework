/**
 * @file    stm32f446xx_i2c_driver.h
 * @brief   STM32F446RE I2C driver interface.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_I2C_DRIVER_H_
#define INC_STM32F446XX_I2C_DRIVER_H_

#include "stm32f446xx.h"

/*
 * Configuration structure for I2Cx peripheral
 */
typedef struct
{
	uint32_t	scl_speed;					// SCL frequency in Hz, possible values from @scl_speed
	uint8_t		device_address;				// Own 7-bit address, which lands in bits 7:1 of OAR1
	uint8_t		ack_control;				// Possible values from @ack_control
	uint8_t		fm_duty_cycle;				// Possible values from @fm_duty_cycle
	uint8_t		reserved;					// explicit tail padding, not used
}I2C_Config_t;

typedef struct I2C_Handle_t I2C_Handle_t;

/*
 * @I2C_CALLBACK_T
 * Per-handle event callback. Runs in ISR context; the user context is passed
 * first. The callback must be short and ISR-safe and must defer task work.
 */
typedef void (*I2C_EventCallback_t)(void *user_context, I2C_Handle_t *i2c_handle, uint8_t event);

/*
 * Handle structure for I2Cx peripheral
 */
struct I2C_Handle_t
{
	I2C_RegDef_t	*i2c_regs; // I2Cx base address (I2C1 ... I2C3)
	I2C_Config_t	config; // SCL speed, own address, ACK control, FM duty cycle
	uint8_t *tx_buffer; // App. Tx buffer, held by the driver during an IT send
	uint8_t *rx_buffer; // App. Rx buffer, filled by the driver during an IT receive
	uint32_t tx_len; // Bytes left to transmit, 0 when idle
	uint32_t rx_len; // Bytes left to receive, 0 when idle
	uint8_t tx_rx_state; // Possible values from @I2C_STATES
	uint8_t dev_addr; // Slave address of the transfer in progress
	uint8_t reserved_0[2]; // explicit padding before rx_size
	uint32_t rx_size; // length the receive started with, the last byte needs it
	uint8_t sr; // Possible values from @I2C_SR
	uint8_t reserved_1[3]; // explicit tail padding, not used
	I2C_EventCallback_t	event_callback; // Optional per-handle event callback
	void *user_context; // Opaque context passed to event_callback
};

/*
 * @scl_speed
 * SCL frequency the master drives the bus at, in Hz
 */

#define I2C_SCL_SPEED_SM		100000
#define I2C_SCL_SPEED_FM4K		400000
#define I2C_SCL_SPEED_FM2K		200000

/*
 * @ack_control
 * Whether the peripheral ACKs its own slave address and the bytes it receives
 */

#define I2C_ACK_ENABLE		1
#define I2C_ACK_DISABLE		0

/*
 * @I2C_DATA_INVALID
 * Returned by I2C_SlaveReceiveData() when the port is NULL, so no byte was read.
 */

#define I2C_DATA_INVALID		0

/*
 * @fm_duty_cycle
 * Fast mode duty cycle: the t_low/t_high ratio that the F/S and DUTY bits of CCR select
 */

#define I2C_FM_DUTY_2			0
#define I2C_FM_DUTY_16_9		1

/*
 * @I2C_STATES
 * I2C application states
 */

#define I2C_READY			0
#define I2C_BUSY_IN_RX		1
#define I2C_BUSY_IN_TX		2

/*
 * @I2C_SR
 * Repeated start: whether a master transfer leaves the bus busy instead of releasing it with a
 * STOP condition, so the next one begins with a repeated start
 */

#define I2C_DISABLE_SR		RESET
#define I2C_ENABLE_SR		SET

/*
 * @I2C_FLAGS
 * I2C related status flag definitions, each one for GetFlagStatus
 */

#define I2C_FLAG_SB				(1U << I2C_SR1_SB)
#define I2C_FLAG_ADDR			(1U << I2C_SR1_ADDR)
#define I2C_FLAG_BTF			(1U << I2C_SR1_BTF)
#define I2C_FLAG_ADD10			(1U << I2C_SR1_ADD10)
#define I2C_FLAG_STOPF			(1U << I2C_SR1_STOPF)
#define I2C_FLAG_RXNE			(1U << I2C_SR1_RXNE)
#define I2C_FLAG_TXE			(1U << I2C_SR1_TXE)
#define I2C_FLAG_BERR			(1U << I2C_SR1_BERR)
#define I2C_FLAG_ARLO			(1U << I2C_SR1_ARLO)
#define I2C_FLAG_AF				(1U << I2C_SR1_AF)
#define I2C_FLAG_OVR			(1U << I2C_SR1_OVR)
#define I2C_FLAG_TIMEOUT		(1U << I2C_SR1_TIMEOUT)

/*
 * @I2C_TIMEOUT
 * Poll budget of every blocking wait in this driver, counted in SR1 reads: the driver owns
 * no time base, so a wait spends a counted number of polls, not milliseconds
 */

#define I2C_TIMEOUT_LOOPS		1000000U

/*
 * @I2C_EVENTS
 * Events the driver reports through I2C_ApplicationEventCallback: the end of a transfer, the
 * stop a slave detected, the two slave data handshakes and the five error interrupts
 */
#define I2C_EV_TX_CMPLT			0
#define I2C_EV_RX_CMPLT			1
#define I2C_EV_STOP				2
#define I2C_ERROR_BERR			3
#define I2C_ERROR_ARLO			4
#define I2C_ERROR_AF			5
#define I2C_ERROR_OVR			6
#define I2C_ERROR_TIMEOUT		7
#define I2C_EV_DATA_REQ			8
#define I2C_EV_DATA_RCV			9

/******************************************************************************************
 *								APIs supported by this driver
 *		 For more information about the APIs check the function definitions
******************************************************************************************/

/*
 * Peripheral Clock setup
 */

/*********************************************************************
 * @fn                I2C_PeripheralClockControl
 *
 * @brief             Enables or disables the clock of I2Cx in RCC_APB1ENR: I2C1, I2C2 and I2C3
 *                    all hang on APB1. The clock must be running before any register of the
 *                    peripheral is written. Blocking, no interrupt involvement. A thin
 *                    wrapper over PeripheralClockControl through PERIPHERAL_CLOCK_CONTROL, so the
 *                    clock table stays private to this driver.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral (I2C1 ... I2C3)
 * @param[in]         enable: ENABLE sets the peripheral clock, DISABLE clears it
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid I2C
 *                    instance or enable other than ENABLE/DISABLE
 *
 * @Note              An i2c_regs outside I2C1 ... I2C3 has no row in the clock table, so it returns
 *                    STATUS_INVALID_PARAM: only those three instances have a clock enable bit. The
 *                    peripheral registers are not reset here, see I2C_DeInit.
 */
Status_t I2C_PeripheralClockControl(I2C_RegDef_t *i2c_regs, uint8_t enable);

/*
 * Init and De-init
 */

/*********************************************************************
 * @fn                I2C_Init
 *
 * @brief             Enables the peripheral clock and programs the peripheral from i2c_handle:
 *                    the ACK bit of CR1, the FREQ field of CR2, the own address in OAR1, and
 *                    CCR and TRISE from the requested SCL speed. Blocking.
 *
 * @param[in]         i2c_handle: handle holding i2c_regs and the four config fields
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid handle,
 *                    unsupported SCL speed, unrepresentable CCR divisor, address above 0x7F,
 *                    or invalid ACK/duty-cycle value.
 *
 * @Note              CR1 is written as a whole with ACK as its only set bit, so a peripheral an
 *                    earlier session left enabled is disabled here; that is required, because
 *                    CCR, TRISE and OAR1 cannot be written while PE is set. Call
 *                    I2C_PeripheralControl(i2c_regs, ENABLE) afterwards. The speed fields are only
 *                    correct while APB1 still runs at the frequency this reads.
 */
Status_t I2C_Init(I2C_Handle_t *i2c_handle);

/*********************************************************************
 * @fn                I2C_ValidateConfig
 *
 * @brief             Validates an I2C configuration and computes whether its
 *                    CCR divisor is representable, without touching hardware.
 *
 * @param[in]         config: configuration to validate; must not be NULL
 *
 * @return            STATUS_OK when valid, STATUS_INVALID_PARAM on NULL config,
 *                    unsupported speed, address/ACK/duty/CCR range, STATUS_ERROR
 *                    when the APB1 clock value is unavailable (0)
 *
 * @Note              Same checks I2C_Init performs before its first register
 *                    access, exposed for HAL pre-apply validation so a failed
 *                    configuration never mutates the active hardware state.
 */
Status_t I2C_ValidateConfig(const I2C_Config_t *config);

/*********************************************************************
 * @fn                I2C_SlaveInit
 *
 * @brief             Configures one I2C instance as a 7-bit slave: enables the
 *                    peripheral clock, programs the own 7-bit address into
 *                    OAR1, sets the reserved bit 14, enables ACK so the
 *                    peripheral answers its address and received bytes,
 *                    enables the slave interrupts, enables the peripheral,
 *                    and leaves it ready for slave interrupt handling (the
 *                    application arms I2C_IRQHandling in the EV/ER ISRs).
 *                    Blocking.
 *
 * @param[in]         i2c_handle: handle of the I2C instance to configure
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL/invalid handle or
 *                    port, or when device_address is above 0x7F.
 *
 * @Note              The function enables the I2C peripheral clock, clears PE first, so it may
 *                    be called on a peripheral that is already enabled; a transfer in progress
 *                    is aborted. The caller must still enable the I2C event and error interrupts
 *                    in the NVIC. Only the 7-bit own-address field and reserved bit 14 of OAR1
 *                    are written: ADDMODE keeps the value I2C_AddressingMode and I2C_Init gave it;
 *                    call I2C_AddressingMode separately for 10-bit addressing.
 */
Status_t I2C_SlaveInit(I2C_Handle_t *i2c_handle);

/*********************************************************************
 * @fn                I2C_DeInit
 *
 * @brief             Resets I2Cx through the RCC peripheral reset: asserts the reset bit of
 *                    APB1RSTR and releases it again, which returns every register of the
 *                    peripheral to its reset value. Blocking, no interrupt involvement.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral to reset (I2C1 ... I2C3)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid I2C
 *                    instance
 *
 * @Note              An i2c_regs outside I2C1 ... I2C3 is not reset and returns STATUS_INVALID_PARAM. The
 *                    peripheral clock is
 *                    left enabled, and the handle of a transfer in progress is not touched, so
 *                    an interrupted IT transfer keeps its BUSY state until the application
 *                    closes it with I2C_CloseSendData or I2C_CloseReceiveData.
 */
Status_t I2C_DeInit(I2C_RegDef_t *i2c_regs);

/*
 * Other Peripheral Control APIs
 */

/*********************************************************************
 * @fn                I2C_PeripheralControl
 *
 * @brief             Sets or clears the PE bit of CR1, which enables and disables the I2C
 *                    peripheral. Blocking, no interrupt involvement.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral (I2C1 ... I2C3)
 * @param[in]         enable: ENABLE sets PE, DISABLE clears it; any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL/invalid port or
 *                    invalid enable
 *
 * @Note              CCR, TRISE and OAR1 cannot be written while PE is set, which is why
 *                    I2C_Init leaves PE cleared and the application enables it afterwards.
 *                    Clearing PE in the middle of a transfer aborts it on the wire: SDA and SCL
 *                    are released and the slave sees a truncated frame. A NULL port is ignored.
 */
Status_t I2C_PeripheralControl(I2C_RegDef_t *i2c_regs, uint8_t enable);

/*********************************************************************
 * @fn                I2C_ManageAcking
 *
 * @brief             Sets or clears the ACK bit of CR1, which decides whether the peripheral
 *                    ACKs the bytes it receives and its own slave address. Blocking.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral (I2C1 ... I2C3)
 * @param[in]         enable: I2C_ACK_ENABLE sets ACK, I2C_ACK_DISABLE clears it; any other
 *                    value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid port or
 *                    invalid enable
 *
 * @Note              A master receiving more than one byte has to clear ACK before the last one,
 *                    otherwise the slave keeps sending and the bus is never released. The driver
 *                    restores ACK at the end of such a receive when the configuration asked for
 *                    it. A NULL port returns STATUS_INVALID_PARAM and changes nothing.
 */
Status_t I2C_ManageAcking(I2C_RegDef_t *i2c_regs, uint8_t enable);

/*********************************************************************
 * @fn                I2C_NoiseFilterConfig
 *
 * @brief             Configures the analog and digital noise filters in
 *                    I2C_FLTR. digital_filter is the digital filter value (0-15,
 *                    0 = filter off), ANOFF disables the analog filter
 *                    when set. Blocking.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral
 * @param[in]         digital_filter: digital noise filter value, 0 to 15
 * @param[in]         analog_filter_off: set to disable the analog noise filter
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port or a digital_filter above 15
 *
 * @Note              Must be configured while the I2C is disabled (PE = 0).
 *                    A NULL port returns STATUS_INVALID_PARAM and writes nothing.
 */
Status_t I2C_NoiseFilterConfig(I2C_RegDef_t *i2c_regs, uint8_t digital_filter, uint8_t analog_filter_off);

/*********************************************************************
 * @fn                I2C_AddressingMode
 *
 * @brief             Selects 7-bit or 10-bit addressing mode through the
 *                    ADDMODE bit of OAR1. Blocking.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral
 * @param[in]         mode: I2C_ADDRESSING_7BIT or I2C_ADDRESSING_10BIT
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL port or
 *                    invalid mode.
 *
 * @Note              10-bit mode must be configured while the I2C is disabled.
 */
Status_t I2C_AddressingMode(I2C_RegDef_t *i2c_regs, uint8_t mode);

/*********************************************************************
 * @fn                I2C_DMAEnable
 *
 * @brief             Enables or disables the I2C DMA requests for receive
 *                    (DMAEN in CR2) and transmit. The STM32F4 I2C uses the
 *                    same DMAEN bit for both directions; the DMA controller
 *                    handles direction. Blocking.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral
 * @param[in]         enable: ENABLE sets DMAEN, DISABLE clears it; any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL/invalid port or
 *                    invalid enable
 *
 * @Note              Use with an external DMA driver; this driver does not
 *                    own DMA. A NULL port is ignored.
 */
Status_t I2C_DMAEnable(I2C_RegDef_t *i2c_regs, uint8_t enable);

/*
 * data Send and Receive
 */

/*********************************************************************
 * @fn                I2C_MasterSendData
 *
 * @brief             Blocking master transmit: generates START, sends the slave address with
 *                    the R/W bit cleared, then polls TXE and stores one byte per iteration
 *                    until len bytes are out, waits for TXE and BTF, and releases the bus with
 *                    STOP unless sr asks for a repeated start.
 *
 * @param[in]         i2c_handle: handle of the I2C instance acting as master
 * @param[in]         tx_buffer: source buffer, len bytes are read from it
 * @param[in]         len: number of bytes to transmit, 0 touches neither the bus nor the handle
 * @param[in]         slave_addr: 7-bit address of the slave, shifted left by the driver
 * @param[in]         sr: I2C_ENABLE_SR keeps the bus busy, I2C_DISABLE_SR generates STOP
 *
 * @return            STATUS_OK when the last byte is out and the bus is released as asked,
 *                    STATUS_INVALID_PARAM on invalid input, STATUS_TIMEOUT when a poll spent I2C_TIMEOUT_LOOPS
 *                    polls without the flag appearing
 *
 * @Note              Every poll on SB, ADDR, TXE or BTF is bounded by I2C_TIMEOUT_LOOPS, so a
 *                    slave that stretches the clock or NACKs the address reports instead of
 *                    holding the call forever. Use the IT variant when the wait itself must not
 *                    block. A NULL handle or port, an empty request or a slave_addr above 0x7F
 *                    returns STATUS_INVALID_PARAM and touches nothing.
 */
Status_t I2C_MasterSendData(I2C_Handle_t *i2c_handle, uint8_t *tx_buffer, uint32_t len, uint8_t slave_addr, uint8_t sr);

/*********************************************************************
 * @fn                I2C_MasterReceiveData
 *
 * @brief             Blocking master receive: generates START, sends the slave address with the
 *                    R/W bit set, then polls RXNE and reads DR until len bytes are in. A single
 *                    byte is NACKed and the bus released before DR is read; a longer transfer
 *                    NACKs and releases the bus when two bytes are left. ACK is restored
 *                    afterwards when the configuration asked for it.
 *
 * @param[in]         i2c_handle: handle of the I2C instance acting as master
 * @param[in]         rx_buffer: destination buffer, len bytes are written to it
 * @param[in]         len: number of bytes to receive, 0 touches neither the bus nor the handle
 * @param[in]         slave_addr: 7-bit address of the slave, shifted left by the driver
 * @param[in]         sr: I2C_ENABLE_SR keeps the bus busy, I2C_DISABLE_SR generates STOP
 *
 * @return            STATUS_OK when all len bytes were read, STATUS_INVALID_PARAM on invalid input,
 *                    STATUS_TIMEOUT when a poll spent I2C_TIMEOUT_LOOPS polls without the flag
 *                    appearing
 *
 * @Note              Every poll on SB, ADDR or RXNE is bounded by I2C_TIMEOUT_LOOPS, for the same
 *                    reason I2C_MasterSendData bounds its polls. A NULL handle or port, an empty
 *                    request or a slave_addr above 0x7F returns STATUS_INVALID_PARAM and touches nothing.
 */
Status_t I2C_MasterReceiveData(I2C_Handle_t *i2c_handle, uint8_t *rx_buffer, uint32_t len,
		uint8_t slave_addr, uint8_t sr);

/*********************************************************************
 * @fn                I2C_MemWrite
 *
 * @brief             Blocking master write to a slave memory address: generates START, sends
 *                    the slave address (write), sends the memory address (mem_addr_size bytes,
 *                    MSB first), then writes the data buffer, and releases the bus with STOP.
 *                    Every poll is bounded by I2C_TIMEOUT_LOOPS so a missing slave reports
 *                    instead of hanging. There is no interrupt-driven memory transfer in this
 *                    driver, so a caller that cannot afford the wait uses I2C_MasterSendDataIT.
 *
 * @param[in]         i2c_handle: handle of the I2C instance acting as master
 * @param[in]         slave_addr: 7-bit address of the slave
 * @param[in]         mem_address: memory address inside the slave device
 * @param[in]         mem_addr_size: number of bytes of the memory address (1 or 2)
 * @param[in]         data: source buffer, data_len bytes are written
 * @param[in]         data_len: number of data bytes to write
 *
 * @return            STATUS_OK when all bytes are written and STOP is on the wire,
 *                    STATUS_INVALID_PARAM on invalid input, STATUS_TIMEOUT when a wait runs out.
 *
 * @Note              mem_addr_size must be 1 or 2; anything else is rejected. A NULL handle,
 *                    port or data, a data_len of 0, or a slave_addr above 0x7F returns
 *                    STATUS_INVALID_PARAM and touches nothing.
 */
Status_t I2C_MemWrite(I2C_Handle_t *i2c_handle, uint8_t slave_addr,
						uint16_t mem_address, uint8_t mem_addr_size,
						uint8_t *data, uint32_t data_len);

/*********************************************************************
 * @fn                I2C_MemRead
 *
 * @brief             Blocking master read from a slave memory address: generates START, sends
 *                    the slave address (write), sends the memory address (mem_addr_size bytes,
 *                    MSB first), generates a repeated START, sends the slave address (read),
 *                    then reads data_len bytes into data and releases the bus with STOP.
 *                    Every poll is bounded by I2C_TIMEOUT_LOOPS.
 *
 * @param[in]         i2c_handle: handle of the I2C instance acting as master
 * @param[in]         slave_addr: 7-bit address of the slave
 * @param[in]         mem_address: memory address inside the slave device
 * @param[in]         mem_addr_size: number of bytes of the memory address (1 or 2)
 * @param[out]        data: destination buffer, data_len bytes are written to it
 * @param[in]         data_len: number of data bytes to read
 *
 * @return            STATUS_OK when all bytes were read and STOP is on the wire,
 *                    STATUS_INVALID_PARAM on invalid input, STATUS_TIMEOUT when a wait runs out.
 *
 * @Note              mem_addr_size must be 1 or 2; anything else is rejected. A NULL handle,
 *                    port or data, a data_len of 0, or a slave_addr above 0x7F returns
 *                    STATUS_INVALID_PARAM and touches nothing.
 */
Status_t I2C_MemRead(I2C_Handle_t *i2c_handle, uint8_t slave_addr,
						uint16_t mem_address, uint8_t mem_addr_size,
						uint8_t *data, uint32_t data_len);

/*********************************************************************
 * @fn                I2C_GenerateStopCondition
 *
 * @brief             Sets the STOP bit of CR1, which releases the bus: the master stops driving
 *                    SCL and SDA. Blocking, no interrupt involvement.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral (I2C1 ... I2C3)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port
 *
 * @Note              The hardware clears STOP by itself once the STOP condition is on the wire,
 *                    so the caller neither waits for it nor clears the bit. Setting STOP also
 *                    clears BTF, which is what ends a transmit that waited on BTF. A NULL port
 *                    returns STATUS_INVALID_PARAM and changes nothing.
 */
Status_t I2C_GenerateStopCondition(I2C_RegDef_t *i2c_regs);

/*********************************************************************
 * @fn                I2C_MasterSendDataIT
 *
 * @brief             Non-blocking master transmit: stores the buffer and length in the handle,
 *                    marks tx_rx_state as I2C_BUSY_IN_TX, generates START and arms ITBUFEN,
 *                    ITEVTEN and ITERREN, so the event interrupt walks the address phase and
 *                    the byte phase. Returns the state it found.
 *
 * @param[in]         i2c_handle: handle of the I2C instance acting as master
 * @param[in]         tx_buffer: source buffer, kept by the driver until the last byte
 * @param[in]         len: number of bytes to transmit, must not be 0
 * @param[in]         slave_addr: 7-bit address of the slave, shifted left by the driver
 * @param[in]         sr: I2C_ENABLE_SR keeps the bus busy, I2C_DISABLE_SR generates STOP
 *
 * @return            Previous tx_rx_state: I2C_READY when the transfer started, or the busy state
 *                    that refused it; a NULL handle or port returns I2C_BUSY_IN_TX.
 *
 * @Note              The start is refused when len is 0, because tx_len would wrap around in the
 *                    ISR instead of reaching 0, when slave_addr is above 0x7F, or when a
 *                    transfer is already running. A refused start leaves the bus untouched and
 *                    changes nothing in the handle. I2C_ApplicationEventCallback reports
 *                    I2C_EV_TX_CMPLT on the BTF that follows the last byte, which is when the
 *                    wire is idle.
 */
Status_t I2C_MasterSendDataIT(I2C_Handle_t *i2c_handle, uint8_t *tx_buffer, uint32_t len,
	uint8_t slave_addr, uint8_t sr);

/*********************************************************************
 * @fn                I2C_MasterReceiveDataIT
 *
 * @brief             Non-blocking master receive: stores the buffer and length in the handle,
 *                    marks tx_rx_state as I2C_BUSY_IN_RX, generates START and arms ITBUFEN,
 *                    ITEVTEN and ITERREN, so the event interrupt walks the address phase and
 *                    the byte phase. Returns the state it found.
 *
 * @param[in]         i2c_handle: handle of the I2C instance acting as master
 * @param[in]         rx_buffer: destination buffer, kept by the driver until the last byte
 * @param[in]         len: number of bytes to receive, must not be 0
 * @param[in]         slave_addr: 7-bit address of the slave, shifted left by the driver
 * @param[in]         sr: I2C_ENABLE_SR keeps the bus busy, I2C_DISABLE_SR generates STOP
 *
 * @return            Previous tx_rx_state: I2C_READY when the reception started, or the busy state
 *                    that refused it; a NULL handle or port returns I2C_BUSY_IN_RX.
 *
 * @Note              The start is refused when len is 0, when slave_addr is above 0x7F or when a
 *                    transfer is already running, and a refused start leaves the bus untouched.
 *                    rx_size keeps the requested length because the last byte is handled
 *                    differently from the rest. An AF error from the ISR closes the reception,
 *                    so a slave that NACKs the address does not leave tx_rx_state busy forever.
 */
Status_t I2C_MasterReceiveDataIT(I2C_Handle_t *i2c_handle, uint8_t *rx_buffer, uint32_t len,
	uint8_t slave_addr, uint8_t sr);

/*********************************************************************
 * @fn                I2C_CloseSendData
 *
 * @brief             Ends an interrupt transmit: disables ITBUFEN and ITEVTEN, drops the buffer
 *                    pointer, clears tx_len and returns tx_rx_state to I2C_READY. Call it from the
 *                    ISR at the end of a transfer, or from the application to abort one.
 *                    Blocking.
 *
 * @param[in]         i2c_handle: handle whose transmission is being closed
 *
 * @return            None
 *
 * @Note              Only the interrupts are stopped: a byte already handed to DR is still
 *                    shifted out and PE is left untouched, so the peripheral stays enabled and
 *                    the bus is not released. To end the traffic on the wire as well, generate
 *                    the STOP condition with I2C_GenerateStopCondition. A NULL handle or port
 *                    is ignored.
 */
Status_t I2C_CloseSendData(I2C_Handle_t *i2c_handle);

/*********************************************************************
 * @fn                I2C_CloseReceiveData
 *
 * @brief             Ends an interrupt receive: disables ITBUFEN and ITEVTEN, drops the buffer
 *                    pointer, clears rx_len and rx_size, returns tx_rx_state to I2C_READY and
 *                    restores ACK when the configuration asked for it. Blocking.
 *
 * @param[in]         i2c_handle: handle whose reception is being closed
 *
 * @return            None
 *
 * @Note              The bus is not released here, see I2C_CloseSendData. ACK is restored
 *                    because a receive of more than one byte clears it before the last byte, and
 *                    leaving it clear would NACK every later transfer. A NULL handle or port
 *                    is ignored.
 */
Status_t I2C_CloseReceiveData(I2C_Handle_t *i2c_handle);

/*
 * Slave Send and Receive
 */

/*********************************************************************
 * @fn                I2C_SlaveSendData
 *
 * @brief             Stores one byte in DR, which hands it to a master that addressed this
 *                    peripheral for a read. Blocking, no interrupt involvement.
 *
 * @param[in]         i2c: base address of the I2C peripheral acting as slave
 * @param[in]         data: byte to hand to the master
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port
 *
 * @Note              The caller owns the synchronization: call it once
 *                    I2C_ApplicationEventCallback reported I2C_EV_DATA_REQ, or from the
 *                    interrupt handler. Storing a byte while TXE is clear overwrites the byte
 *                    the peripheral has not shifted out yet. A NULL/invalid port returns STATUS_INVALID_PARAM
 *                    and writes nothing.
 */
Status_t I2C_SlaveSendData(I2C_RegDef_t *i2c, uint8_t data);

/*********************************************************************
 * @fn                I2C_SlaveReceiveData
 *
 * @brief             Reads one byte from DR, which is the byte a master addressed to this
 *                    peripheral for a write has just shifted in. Blocking, no interrupt
 *                    involvement.
 *
 * @param[in]         i2c: base address of the I2C peripheral acting as slave
 *
 * @return            The byte read from DR, I2C_DATA_INVALID when the port is NULL
 *
 * @Note              The caller owns the synchronization: call it once
 *                    I2C_ApplicationEventCallback reported I2C_EV_DATA_RCV, or from the
 *                    interrupt handler. Reading DR while RXNE is clear returns whatever the data
 *                    register holds, not a byte the master sent.
 */
uint8_t I2C_SlaveReceiveData(I2C_RegDef_t *i2c);

/*********************************************************************
 * @fn                I2C_SlaveEnableDisableCallbackEvents
 *
 * @brief             Sets or clears ITEVTEN, ITBUFEN and ITERREN in CR2 together, which arms or
 *                    disarms every interrupt a slave needs to answer a master. Blocking.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral (I2C1 ... I2C3)
 * @param[in]         enable: ENABLE sets the three bits, DISABLE clears them; any other value
 *                    is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL/invalid port or
 *                    invalid enable
 *
 * @Note              The three bits are handled as one unit on purpose: arming only ITEVTEN
 *                    leaves ADDR serviced but TXE and RXNE unreported, so the slave never
 *                    answers the data phase. A master transfer does not need this call, because
 *                    I2C_MasterSendDataIT and I2C_MasterReceiveDataIT arm the same bits.
 */
Status_t I2C_SlaveEnableDisableCallbackEvents(I2C_RegDef_t *i2c_regs, uint8_t enable);

/*********************************************************************
 * @fn                I2C_ClearFlag
 *
 * @brief             Clears the requested flags in SR1 through the shared ClearFlag primitive.
 *                    SB, ADDR, BTF, STOPF, RXNE and TXE clear on specific register accesses and
 *                    are masked out here. Blocking, no interrupt involvement.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral
 * @param[in]         flag: I2C_FLAG_* mask to clear, several flags may be ORed
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port
 *
 * @Note              The write-0 flags are BERR, ARLO, AF, OVR and TIMEOUT. A NULL port returns
 *                    STATUS_INVALID_PARAM and writes nothing.
 */
Status_t I2C_ClearFlag(I2C_RegDef_t *i2c_regs, uint32_t flag);

/*
 * IRQ Configuration and ISR handling
 */

/*********************************************************************
 * @fn                I2C_EV_IRQHandling
 *
 * @brief             Handles one I2C event interrupt: SB runs the address phase of a master
 *                    transfer, ADDR is cleared with the sequence the reference manual gives,
 *                    BTF closes a finished transmit, STOPF is cleared and reported in slave
 *                    mode, and TXE and RXNE move one byte. Each event is only acted upon while
 *                    its interrupt enable in CR2 is set.
 *
 * @param[in]         i2c_handle: handle of the I2C instance that raised the interrupt
 *
 * @return            None
 *
 * @Note              Call it from the event IRQ handler only. Runs in interrupt context, so
 *                    every action it takes has to stay short. The slave data events report to
 *                    the application instead of touching DR, because only the application knows
 *                    whether it wants to answer. A NULL handle or port is ignored.
 *
 *                    Each instance has two IRQ lines, and both are enabled with
 *                    NVIC_IRQInterruptConfig: this one carries the transfer handshake, the other
 *                    carries BERR, ARLO, AF, OVR and TIMEOUT into I2C_ER_IRQHandling. Enabling
 *                    only the event line leaves the error flags uncleared and unreported.
 */
void I2C_EV_IRQHandling(I2C_Handle_t *i2c_handle);

/*********************************************************************
 * @fn                I2C_ER_IRQHandling
 *
 * @brief             Handles one I2C error interrupt: for each of BERR, ARLO, AF, OVR and
 *                    TIMEOUT it clears the flag in SR1 and reports the matching I2C_ERROR_*
 *                    event, but only while ITERREN in CR2 is set. An error on a transfer in
 *                    progress also closes that transfer.
 *
 * @param[in]         i2c_handle: handle of the I2C instance that raised the interrupt
 *
 * @return            None
 *
 * @Note              Call it from the error IRQ handler only. Runs in interrupt context. The
 *                    ITERREN gate is what keeps a flag the application cleared by hand from
 *                    being reported twice. AF is the one a master meets in normal use: it is
 *                    the NACK of a slave that is not there; it closes the transfer so the
 *                    handle does not stay busy and, in master mode, releases the bus with a
 *                    STOP, because hardware only releases SDA on a NACK. A NULL handle or port
 *                    is ignored.
 */
void I2C_ER_IRQHandling(I2C_Handle_t *i2c_handle);

/*
 * Application callback
 */

/*********************************************************************
 * @fn                I2C_ApplicationEventCallback
 *
 * @brief             Weak hook the driver calls at the end of a transfer, on a stop a slave
 *                    detected, on the two slave data handshakes and on an error interrupt. The
 *                    default body is empty; the application implements its own version with the
 *                    same name to receive the events. Runs in interrupt context.
 *
 * @param[in]         i2c_handle: handle of the I2C instance that raised the event
 * @param[in]         event: event from @I2C_EVENTS
 *
 * @return            None
 *
 * @Note              Keep the body short, it is called from the I2C ISR. The handle is the one
 *                    the application passed to the transfer that is ending, so a callback on a
 *                    closed transfer already sees tx_rx_state I2C_READY.
 */
void I2C_ApplicationEventCallback(I2C_Handle_t *i2c_handle, uint8_t event);

/*********************************************************************
 * @fn                I2C_RegisterEventCallback
 *
 * @brief             Registers a per-handle event callback with its user context.
 *                    Pass NULL to fall back to the weak I2C_ApplicationEventCallback.
 *                    The callback runs in ISR context and must be short and ISR-safe.
 *
 * @param[in]         i2c_handle: handle with a valid I2C instance
 * @param[in]         callback: callback, or NULL to use the weak callback
 * @param[in]         user_context: context passed first to callback
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid handle
 */
Status_t I2C_RegisterEventCallback(I2C_Handle_t *i2c_handle, I2C_EventCallback_t callback,
	void *user_context);

/* @I2C_ADDRESSING_MODE
 * 7-bit (default) or 10-bit slave addressing
 */
#define I2C_ADDRESSING_7BIT			0
#define I2C_ADDRESSING_10BIT		1

/*********************************************************************
 * @fn                I2C_IsBusBusy
 *
 * @brief             Tests the BUSY bit of SR2 and reports whether the peripheral currently
 *                    sees a transfer on the bus. Blocking, no interrupt involvement.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral (I2C1 ... I2C3)
 *
 * @return            FLAG_SET when the bus is taken, FLAG_RESET when it is free or the port
 *                    is NULL
 *
 * @Note              Hardware sets BUSY when it detects START and clears it when it detects
 *                    STOP, so a master that lost the bus (a slave stretching forever, or SDA
 *                    held low by another master) can be detected before a transfer is started.
 *                    BUSY lives in SR2, which is why GetFlagStatus cannot reach it. This
 *                    only ever reads; reading SR2 does not clear anything.
 */
uint8_t I2C_IsBusBusy(I2C_RegDef_t *i2c_regs);

/*
 * Non-blocking polling primitives for HAL timeout-owned transfers
 */

/*********************************************************************
 * @fn                I2C_GetFlagStatus
 *
 * @brief             Reads SR1 and reports whether the requested flag bit is
 *                    set. Non-blocking, no interrupt involvement.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral
 * @param[in]         flag: I2C_FLAG_* mask to test
 *
 * @return            FLAG_SET when any requested bit is set, FLAG_RESET when
 *                    clear or the instance/flag argument is invalid
 *
 * @Note              This primitive does not wait and does not clear flags.
 *                    Reading SR1 here must be paired with the required DR or
 *                    SR2 access for flags that clear on a register sequence;
 *                    the caller owns that protocol sequence.
 */
uint8_t I2C_GetFlagStatus(I2C_RegDef_t *i2c_regs, uint32_t flag);

/*********************************************************************
 * @fn                I2C_GenerateStartCondition
 *
 * @brief             Sets the START bit of CR1, which makes the master take
 *                    the bus. Non-blocking, no interrupt involvement.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a
 *                    NULL/invalid I2C instance
 *
 * @Note              The caller must check I2C_IsBusBusy() before generating
 *                    START and wait for the SB flag (through I2C_GetFlagStatus)
 *                    with its own time base.
 */
Status_t I2C_GenerateStartCondition(I2C_RegDef_t *i2c_regs);

/*********************************************************************
 * @fn                I2C_ClearAddrFlag
 *
 * @brief             Clears the ADDR flag using the SR1-then-SR2 read
 *                    sequence required by the reference manual. Blocking, no
 *                    interrupt involvement.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a
 *                    NULL/invalid I2C instance
 *
 * @Note              For a one-byte master receive, clear ACK before calling
 *                    this primitive as required by the receive sequence.
 */
Status_t I2C_ClearAddrFlag(I2C_RegDef_t *i2c_regs);

/*********************************************************************
 * @fn                I2C_TryWriteByte
 *
 * @brief             Non-blocking attempt to hand one byte to DR: succeeds
 *                    only when TXE is already set. No waiting.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral
 * @param[in]         data: byte to write to DR
 *
 * @return            STATUS_OK when the byte was written, STATUS_BUSY when TXE
 *                    was not set (nothing written), STATUS_INVALID_PARAM on a
 *                    NULL/invalid instance
 *
 * @Note              The caller owns the surrounding START/ADDR/STOP or
 *                    repeated-START protocol and its timeout deadline.
 */
Status_t I2C_TryWriteByte(I2C_RegDef_t *i2c_regs, uint8_t data);

/*********************************************************************
 * @fn                I2C_SendAddress
 *
 * @brief             Writes the 7-bit slave address plus R/W bit to DR as the
 *                    EV5 address byte (after SB is set). Non-blocking.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral
 * @param[in]         slave_addr: 7-bit slave address (0x00..0x7F)
 * @param[in]         is_read: 0 for write, 1 for read
 *
 * @return            STATUS_OK when the address byte was written,
 *                    STATUS_INVALID_PARAM on a NULL/invalid instance, address
 *                    above 0x7F, or is_read other than 0/1
 *
 * @Note              The caller owns START/SB/ADDR/AF polling and deadline.
 *                    Reading SR1 followed by this DR write clears SB.
 */
Status_t I2C_SendAddress(I2C_RegDef_t *i2c_regs, uint8_t slave_addr, uint8_t is_read);

/*********************************************************************
 * @fn                I2C_TryReadByte
 *
 * @brief             Non-blocking attempt to read one byte from DR: succeeds
 *                    only when RXNE is already set. No waiting.
 *
 * @param[in]         i2c_regs: base address of the I2C peripheral
 * @param[out]        data: destination for the byte read from DR; unchanged
 *                    on STATUS_BUSY or STATUS_ERROR
 *
 * @return            STATUS_OK when a byte was read, STATUS_BUSY when RXNE was
 *                    not set, STATUS_ERROR when a bus/protocol error flag was
 *                    set (byte consumed but not published), STATUS_INVALID_PARAM
 *                    on a NULL/invalid instance or NULL data
 *
 * @Note              The caller owns the ACK/NACK/STOP sequence and timeout
 *                    deadline. Error flags are checked before publishing data.
 */
Status_t I2C_TryReadByte(I2C_RegDef_t *i2c_regs, uint8_t *data);

/*********************************************************************
 * @fn                I2C_AbortMaster
 *
 * @brief             Best-effort master transfer abort: clears BERR, ARLO, AF,
 *                    OVR and TIMEOUT error flags in SR1, generates STOP when
 *                    the peripheral is still master of the bus, and restores
 *                    the configured ACK state. Non-waiting.
 *
 * @param[in]         i2c_handle: handle of the I2C instance to abort
 *
 * @return            STATUS_OK when all steps succeeded, first failing status
 *                    otherwise, STATUS_INVALID_PARAM on a NULL/invalid handle
 *
 * @Note              This primitive does not wait for STOP/BUSY completion;
 *                    the HAL caller owns any bounded bus-free wait and must
 *                    reconfigure the instance after a timeout or error once a
 *                    transaction has started. Blocks: no.
 */
Status_t I2C_AbortMaster(I2C_Handle_t *i2c_handle);

#endif /* INC_STM32F446XX_I2C_DRIVER_H_ */
