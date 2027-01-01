/**
 * @file    stm32f446xx_usart_driver.h
 * @brief   STM32F446RE USART driver interface.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_USART_DRIVER_H_
#define INC_STM32F446XX_USART_DRIVER_H_

#include "stm32f446xx.h"

/*
 * Configuration structure for USARTx peripheral
 */
typedef struct
{
	uint8_t		mode;							// Possible values from @USART_MODE
	uint8_t		reserved_0[3];					// explicit padding before the 32-bit baud field
	uint32_t	baud;							// Possible values from @USART_BAUD
	uint8_t		stop_bits;						// Possible values from @USART_STOPBITS
	uint8_t		word_length;					// Possible values from @USART_WORDLEN
	uint8_t		parity_control;					// Possible values from @USART_PARITY
	uint8_t		hw_flow_control;				// Possible values from @USART_HW_FLOW
}USART_Config_t;

typedef struct USART_Handle_t USART_Handle_t;

/*
 * @USART_CALLBACK_T
 * Per-handle event callback. Runs in ISR context; the user context is passed
 * first. The callback must be short and ISR-safe and must defer task work.
 */
typedef void (*USART_EventCallback_t)(void *user_context, USART_Handle_t *usart_handle,
	uint8_t event);

/*
 * Handle structure for USARTx peripheral
 */
struct USART_Handle_t
{
	USART_RegDef_t	*usart_regs; // USARTx base address (USART1 ... USART6)
	USART_Config_t	config; // User USART configuration settings
	uint8_t *tx_buffer; // App. Tx buffer, held by the driver during an IT send
	uint8_t *rx_buffer; // App. Rx buffer, filled by the driver during an IT receive
	uint32_t tx_len; // Bytes left to transmit, 0 when idle
	uint32_t rx_len; // Bytes left to receive, 0 when idle
	USART_EventCallback_t	event_callback; // Optional per-handle event callback
	void *user_context; // Opaque context passed to event_callback
	uint8_t tx_busy_state; // Possible values from @USART_STATES
	uint8_t rx_busy_state; // Possible values from @USART_STATES
	uint8_t reserved_1[2]; // explicit tail padding, not used
};

/*
 * @USART_MODE
 * USART transmitter and receiver enable: which engines run once UE is set
 */

#define USART_MODE_ONLY_RX		0
#define USART_MODE_ONLY_TX		1
#define USART_MODE_TXRX			2

/*
 * @USART_BAUD
 * USART standard baud rates in bits per second
 */

#define USART_STD_BAUD_1200			1200
#define USART_STD_BAUD_2400			2400
#define USART_STD_BAUD_9600			9600
#define USART_STD_BAUD_19200		19200
#define USART_STD_BAUD_38400		38400
#define USART_STD_BAUD_57600		57600
#define USART_STD_BAUD_115200		115200
#define USART_STD_BAUD_230400		230400
#define USART_STD_BAUD_460800		460800
#define USART_STD_BAUD_921600		921600
#define USART_STD_BAUD_2M			2000000
#define USART_STD_BAUD_3M			3000000

/*
 * @USART_PARITY
 * USART parity control: whether a parity bit is added and its polarity
 */

#define USART_PARITY_DISABLE		0
#define USART_PARITY_EN_EVEN		1
#define USART_PARITY_EN_ODD			2

/*
 * @USART_WORDLEN
 * USART hardware frame word length mapped to CR1.M. The parity bit occupies the
 * top bit of the programmed word when parity is enabled:
 * - 8-bit word, parity disabled: 8 data bits per frame (1 buffer byte)
 * - 8-bit word, parity enabled: 7 data bits plus parity (1 buffer byte, bit 7 masked)
 * - 9-bit word, parity disabled: 9 data bits per frame (2 buffer bytes)
 * - 9-bit word, parity enabled: 8 data bits plus parity (1 buffer byte)
 */

#define USART_WORDLEN_8BITS		0
#define USART_WORDLEN_9BITS		1

/*
 * @USART_STOPBITS
 * USART number of stop bits inserted at the end of a frame
 */

#define USART_STOPBITS_1		0
#define USART_STOPBITS_0_5		1
#define USART_STOPBITS_2		2
#define USART_STOPBITS_1_5		3

/*
 * @USART_HW_FLOW
 * USART hardware flow control: RTS/CTS handshake using nRTS/nCTS pins
 */

#define USART_HW_FLOW_CTRL_NONE			0
#define USART_HW_FLOW_CTRL_CTS			1
#define USART_HW_FLOW_CTRL_RTS			2
#define USART_HW_FLOW_CTRL_CTS_RTS		3

/*
 * @USART_FLAGS
 * USART related status flag definitions, each one for GetFlagStatus
 */

#define USART_FLAG_PE		(1U << USART_SR_PE)
#define USART_FLAG_FE		(1U << USART_SR_FE)
#define USART_FLAG_NE		(1U << USART_SR_NE)
#define USART_FLAG_ORE		(1U << USART_SR_ORE)
#define USART_FLAG_IDLE		(1U << USART_SR_IDLE)
#define USART_FLAG_RXNE		(1U << USART_SR_RXNE)
#define USART_FLAG_TC		(1U << USART_SR_TC)
#define USART_FLAG_TXE		(1U << USART_SR_TXE)
#define USART_FLAG_LBD		(1U << USART_SR_LBD)
#define USART_FLAG_CTS		(1U << USART_SR_CTS)

/*
 * @USART_TIMEOUT
 * Poll budget of every blocking wait in this driver, counted in SR reads: the driver owns no
 * time base, so a wait spends a counted number of polls instead of a number of milliseconds
 */

#define USART_TIMEOUT_LOOPS		1000000U

/*
 * @USART_STATES
 * USART application states
 */

#define USART_READY				0
#define USART_BUSY_IN_RX		1
#define USART_BUSY_IN_TX		2

/*
 * @USART_EVENTS
 * Events the driver reports through USART_ApplicationEventCallback: the end of a
 * transmit and the end of a receive, an idle line, a CTS change and a line break,
 * plus the parity and line errors
 */

#define USART_EVENT_TX_CMPLT		0
#define USART_EVENT_RX_CMPLT		1
#define USART_EVENT_IDLE			2
#define USART_EVENT_CTS				3
#define USART_EVENT_PE				4
#define USART_ERR_FE				5
#define USART_ERR_NE				6
#define USART_ERR_ORE				7
#define USART_EVENT_LBD				8

/* @USART_ADVANCED_FEATURE
 * Advanced mode selection for USART_AdvancedConfig
 */
#define USART_ADVANCE_NONE			0
#define USART_ADVANCE_LIN			1
#define USART_ADVANCE_SMARTCARD		2
#define USART_ADVANCE_IRDA			3

/******************************************************************************************
 *						APIs supported by this driver
 *	 For more information about the APIs check the function definitions
******************************************************************************************/

/*
 * Peripheral Clock setup
 */

/*********************************************************************
 * @fn                USART_PeripheralClockControl
 *
 * @brief             Enables or disables the clock of USARTx in the RCC enable register:
 *                    USART1 and USART6 hang on APB2, USART2, USART3, UART4 and UART5 on
 *                    APB1. The clock must be running before any register of the peripheral
 *                    is written. Blocking. A thin wrapper over PeripheralClockControl through
 *                    PERIPHERAL_CLOCK_CONTROL, so the clock table stays private to this driver.
 *
 * @param[in]         usart_regs: base address of the USART peripheral (USART1 ... USART6)
 * @param[in]         enable: ENABLE sets the peripheral clock, DISABLE clears it
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid USART
 *                    instance or enable other than ENABLE/DISABLE
 *
 * @Note              An usart_regs outside USART1 ... USART6 has no row in the clock table, so it
 *                    returns STATUS_INVALID_PARAM: only those six instances have a clock enable bit.
 *                    The peripheral registers are not reset here, see USART_DeInit.
 */
Status_t USART_PeripheralClockControl(USART_RegDef_t *usart_regs, uint8_t enable);

/*
 * Init and De-init
 */

/*********************************************************************
 * @fn                USART_Init
 *
 * @brief             Enables the peripheral clock, then builds CR1 (mode, word length,
 *                    parity), CR2 (stop bits) and CR3 (hardware flow control) from
 *                    usart_handle and programs BRR with USART_SetBaudRate. Blocking.
 *
 * @param[in]         usart_handle: handle with usart_regs and the config settings
 *
 * @return            STATUS_OK when the configuration was written, STATUS_INVALID_PARAM on
 *                    invalid input or an unrepresentable baud rate
 *
 * @Note              UE is left cleared, so the peripheral stays disabled: call
 *                    USART_PeripheralControl(usart_regs, ENABLE) after the configuration and
 *                    once the TX/RX pins are set to their USART alternate function. UE is
 *                    cleared first so CR1, CR2, CR3 and BRR can be written and an in-progress
 *                    frame is not truncated; CR1 is then written in one store and CR2/CR3 are
 *                    cleared, the handle IT state is reset and a leftover RXNE byte is drained,
 *                    so nothing a previous session armed or left in DR can leak into the new one.
 *                    A NULL handle or port, a baud rate of 0 or any config field outside its
 *                    macro group leaves the peripheral untouched and returns STATUS_INVALID_PARAM.
 */
Status_t USART_Init(USART_Handle_t *usart_handle);

/*********************************************************************
 * @fn                USART_DeInit
 *
 * @brief             Resets the whole peripheral by setting and clearing its bit in
 *                    RCC->APB1RSTR (USART2, USART3, UART4, UART5) or RCC->APB2RSTR (USART1,
 *                    USART6). Every register returns to its reset value; the peripheral
 *                    clock stays enabled.
 *
 * @param[in]         usart_regs: base address of the USART peripheral (USART1 ... USART6)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid USART
 *                    instance
 *
 * @Note              The peripheral clock keeps running and a handle that points at usart_regs
 *                    is not touched: tx_busy_state and rx_busy_state keep the value they had.
 *                    USART_Init resets them on the next configuration, so an interrupted
 *                    interrupt transfer cannot block the new session. An usart_regs outside
 *                    USART1 ... USART6 returns STATUS_INVALID_PARAM and is not reset.
 */
Status_t USART_DeInit(USART_RegDef_t *usart_regs);

/*********************************************************************
 * @fn                USART_SetBaudRate
 *
 * @brief             Programs BRR with the mantissa and fraction that divide the APB clock
 *                    down to the requested baud rate, honouring the over8 sampling mode
 *                    already set in CR1. Blocking, no interrupt involvement.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 * @param[in]         baud_rate: baud rate in bits per second
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid port,
 *                    zero baud rate, or an unrepresentable value
 *
 * @Note              The clock comes from RCC_GetPCLK2Value for USART1 and USART6 and from
 *                    RCC_GetPCLK1Value for the others, so it matches the bus each instance
 *                    hangs on. BRR must be written while UE is cleared.
 */
Status_t USART_SetBaudRate(USART_RegDef_t *usart_regs, uint32_t baud_rate);

/*********************************************************************
 * @fn                USART_ComputeBRR
 *
 * @brief             Computes the BRR register value from the peripheral clock,
 *                    requested baud rate, and over8 sampling mode without touching
 *                    any hardware register. Returns INVALID_PARAM if the divisor
 *                    cannot be represented in the 12-bit mantissa.
 *
 * @param[in]         pclk_hz: peripheral clock in Hz (must be non-zero)
 * @param[in]         baud_rate: requested baud rate in bits per second
 * @param[in]         over8: 0 for oversampling by 16, 1 for oversampling by 8
 * @param[out]        brr_reg: receives the computed BRR value on success
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM otherwise
 */
Status_t USART_ComputeBRR(uint32_t pclk_hz, uint32_t baud_rate, uint8_t over8, uint32_t *brr_reg);

/*
 * Other Peripheral Control APIs
 */

/*********************************************************************
 * @fn                USART_PeripheralControl
 *
 * @brief             Sets or clears UE in CR1, which enables or disables the peripheral.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 * @param[in]         enable: ENABLE sets UE, DISABLE clears it; any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL/invalid port or
 *                    invalid enable
 *
 * @Note              Clearing UE aborts a frame in progress. Set UE only after CR1, CR2, CR3
 *                    and BRR are programmed, which USART_Init does not do on its own. A NULL
 *                    port is ignored.
 */
Status_t USART_PeripheralControl(USART_RegDef_t *usart_regs, uint8_t enable);

/*
 * data Send and Receive
 */

/*********************************************************************
 * @fn                USART_SendData
 *
 * @brief             Blocking transmit of len bytes: waits for TXE before each store to DR
 *                    and waits for TC at the end. With USART_WORDLEN_9BITS two bytes are
 *                    packed per frame, so len counts bytes and is decremented twice per
 *                    loop when parity is disabled. No interrupt involvement.
 *
 * @param[in]         usart_handle: handle with usart_regs and the config settings
 * @param[in]         tx_buffer: buffer to transmit, packed byte by byte when 9-bit
 * @param[in]         len: number of bytes to transmit
 *
 * @return            STATUS_OK when the last frame has left the shift register,
 *                    STATUS_INVALID_PARAM on invalid input, STATUS_TIMEOUT when TXE or TC stayed
 *                    clear for USART_TIMEOUT_LOOPS polls
 *
 * @Note              The peripheral must be enabled (UE) with the transmitter running (TE)
 *                    before the call. With parity enabled a 9-bit frame carries 8 data bits
 *                    plus the parity the hardware computes, so only one buffer byte is
 *                    consumed per frame. A NULL handle, port or buffer, a len of 0 or an odd
 *                    len with 9-bit frames and no parity is refused. Every frame waits for
 *                    TXE and the last one for TC under USART_TIMEOUT_LOOPS, so a peripheral
 *                    that never flags reports instead of hanging.
 */
Status_t USART_SendData(USART_Handle_t *usart_handle, uint8_t *tx_buffer, uint32_t len);

/*********************************************************************
 * @fn                USART_ReceiveData
 *
 * @brief             Blocking receive of len bytes: waits for RXNE before each read of DR.
 *                    With USART_WORDLEN_9BITS two bytes are unpacked per frame, so len
 *                    counts bytes and is decremented twice per loop when parity is disabled.
 *                    No interrupt involvement.
 *
 * @param[in]         usart_handle: handle with usart_regs and the config settings
 * @param[in]         rx_buffer: destination buffer, unpacked byte by byte when 9-bit
 * @param[in]         len: number of bytes to receive
 *
 * @return            STATUS_OK when all len bytes were read, STATUS_INVALID_PARAM on invalid
 *                    input, STATUS_TIMEOUT when RXNE stayed clear for USART_TIMEOUT_LOOPS polls
 *
 * @Note              The peripheral must be enabled (UE) with the receiver running (RE)
 *                    before the call. With parity enabled a 9-bit frame carries 8 data bits
 *                    plus the parity bit, so only the low 8 bits reach the buffer. Every frame
 *                    waits for RXNE under USART_TIMEOUT_LOOPS, so silence on the line reports
 *                    instead of hanging.
 */
Status_t USART_ReceiveData(USART_Handle_t *usart_handle, uint8_t *rx_buffer, uint32_t len);

/*********************************************************************
 * @fn                USART_GetFlagStatus
 *
 * @brief             Reads one USART status flag through the shared GetFlagStatus
 *                    primitive. Blocking, no interrupt involvement.
 *
 * @param[in]         usart_regs: base address of the USART peripheral (USART1 ... USART6)
 * @param[in]         flag: USART_FLAG_* mask to test; the shared primitive returns
 *                    FLAG_SET when any selected bit is set
 *
 * @return            FLAG_SET when any selected flag bit is set, FLAG_RESET otherwise
 *                    (including NULL/invalid port or zero flag)
 *
 * @Note              This is a read-only helper for polling callers (for example a HAL
 *                    backend waiting for TXE, TC or RXNE with its own millisecond deadline).
 *                    It does not wait, clear flags, or touch interrupt enables.
 */
uint8_t USART_GetFlagStatus(USART_RegDef_t *usart_regs, uint32_t flag);

/*********************************************************************
 * @fn                USART_TryWriteFrame
 *
 * @brief             Non-blocking single-frame transmit attempt: if TXE is set, loads the
 *                    next frame from data into DR and reports how many buffer bytes were
 *                    consumed (1, or 2 for 9-bit frames without parity). No waiting, no
 *                    interrupt involvement.
 *
 * @param[in]         usart_handle: handle with valid usart_regs and config
 * @param[in]         data: frame bytes to load into DR
 * @param[in]         length: bytes available in data; at least one frame width
 * @param[out]        consumed: bytes loaded into DR; written only on STATUS_OK
 *
 * @return            STATUS_OK when one frame was loaded into DR,
 *                    STATUS_BUSY when TXE is not set (retry later),
 *                    STATUS_INVALID_PARAM on NULL/invalid handle, port, data or consumed
 *                    output, or length smaller than one frame
 *
 * @Note              The peripheral must be enabled (UE) with the transmitter enabled (TE).
 *                    This helper does not wait for TC; polling callers wait for TC with
 *                    USART_GetFlagStatus(USART_FLAG_TC) after the last frame. Frame width and
 *                    word-length/parity semantics follow USART_Init/USART_SendData.
 */
Status_t USART_TryWriteFrame(USART_Handle_t *usart_handle, const uint8_t *data,
	uint32_t length, uint32_t *consumed);

/*********************************************************************
 * @fn                USART_TryReadFrame
 *
 * @brief             Non-blocking single-frame receive attempt: if RXNE is set, reads one
 *                    frame from DR into data and reports buffer bytes stored (1, or 2 for
 *                    9-bit frames without parity). No waiting, no interrupt involvement.
 *
 * @param[in]         usart_handle: handle with valid usart_regs and config
 * @param[out]        data: destination buffer for the unpacked frame
 * @param[in]         capacity: bytes available in data; at least one frame width
 * @param[out]        received: bytes stored; written only on STATUS_OK
 *
 * @return            STATUS_OK when one frame was read into data,
 *                    STATUS_BUSY when RXNE is not set (retry later),
 *                    STATUS_ERROR when a parity, framing, noise or overrun flag was set;
 *                    the received frame is consumed and the error flags are cleared by the
 *                    SR-then-DR read sequence but data is not published,
 *                    STATUS_INVALID_PARAM on NULL/invalid handle, port, data or received
 *                    output, or capacity smaller than one frame
 *
 * @Note              The peripheral must be enabled (UE) with the receiver enabled (RE).
 *                    The SR read before DR also clears PE/FE/NE/ORE. The caller owns
 *                    deciding how to report an error; data and received are not modified on
 *                    non-OK statuses.
 */
Status_t USART_TryReadFrame(USART_Handle_t *usart_handle, uint8_t *data,
	uint32_t capacity, uint32_t *received);

/*********************************************************************
 * @fn                USART_SendDataIT
 *
 * @brief             Starts an interrupt-driven transmit of len bytes: stores the buffer and
 *                    its length in the handle, marks tx_busy_state busy and arms TXEIE and
 *                    TCIE, then returns. The USART ISR moves the bytes from then on.
 *
 * @param[in]         usart_handle: handle with usart_regs and the config settings
 * @param[in]         tx_buffer: buffer to transmit, kept by the driver until the last byte
 * @param[in]         len: number of bytes to transmit
 *
 * @return            STATUS_OK when the interrupt transmit started, STATUS_BUSY when a
 *                    transmit is already running, STATUS_INVALID_PARAM on a NULL handle,
 *                    port, buffer, empty length, or partial 9-bit frame, or another
 *                    STATUS_* from enabling the peripheral interrupt.
 *
 * @Note              On any error the handle is left ready and the running transmit, if
 *                    any, is untouched. The matching IRQ line must be enabled in the NVIC
 *                    (NVIC_IRQInterruptConfig) for the transfer to progress.
 */
Status_t USART_SendDataIT(USART_Handle_t *usart_handle, uint8_t *tx_buffer, uint32_t len);

/*********************************************************************
 * @fn                USART_ReceiveDataIT
 *
 * @brief             Starts an interrupt-driven receive of len bytes: stores the buffer and
 *                    its length in the handle, marks rx_busy_state busy and arms RXNEIE, then
 *                    returns. The USART ISR fills the buffer from then on.
 *
 * @param[in]         usart_handle: handle with usart_regs and the config settings
 * @param[in]         rx_buffer: destination buffer, filled by the driver until the last byte
 * @param[in]         len: number of bytes to receive
 *
 * @return            STATUS_OK when the interrupt receive started, STATUS_BUSY when a
 *                    receive is already running, STATUS_INVALID_PARAM on a NULL handle,
 *                    port, buffer, empty length, or partial 9-bit frame, or another
 *                    STATUS_* from enabling the peripheral interrupt.
 *
 * @Note              On any error the handle is left ready and the running receive, if
 *                    any, is untouched. The matching IRQ line must be enabled in the NVIC
 *                    (NVIC_IRQInterruptConfig) for the transfer to progress.
 */
Status_t USART_ReceiveDataIT(USART_Handle_t *usart_handle, uint8_t *rx_buffer, uint32_t len);

/*********************************************************************
 * @fn                USART_SendReceive
 *
 * @brief             Full-duplex interrupt transfer: transmits len bytes from
 *                    tx_buffer and receives len bytes into rx_buffer at the
 *                    same time. USART is full-duplex when both TE and RE are
 *                    enabled, so every byte clocked out is matched by one
 *                    byte clocked in. Both tx_busy_state and rx_busy_state move
 *                    to busy; each direction closes independently and reports
 *                    its own completion event through
 *                    USART_ApplicationEventCallback. Use tx_buffer == NULL
 *                    for receive-only or rx_buffer == NULL for transmit-only.
 *                    Blocking setup only: the actual bytes move in the ISR.
 *
 * @param[in]         usart_handle: handle of the USART instance
 * @param[in]         tx_buffer: bytes to transmit, or NULL for RX-only
 * @param[in]         rx_buffer: bytes to receive into, or NULL for TX-only
 * @param[in]         len: number of bytes to transfer in each direction
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL handle or
 *                    port, on a length of 0, when both buffers are NULL, or if
 *                    either direction is already busy.
 *
 * @Note              The caller must keep both buffers alive until the
 *                    matching completion callback fires. 9-bit word length
 *                    with parity disabled sends/receives two bytes per
 *                    frame, so len must be even in that case.
 */
Status_t USART_SendReceive(USART_Handle_t *usart_handle, uint8_t *tx_buffer, uint8_t *rx_buffer, uint32_t len);

/*********************************************************************
 * @fn                USART_CloseTransmission
 *
 * @brief             Ends an interrupt transmit: disables TXEIE and TCIE, drops the buffer
 *                    pointer, clears tx_len and returns tx_busy_state to USART_READY. Call it
 *                    from the ISR at the end of a transfer, or from the application to abort
 *                    one. Blocking, no interrupt involvement.
 *
 * @param[in]         usart_handle: handle whose transmission is being closed
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL handle or port
 *
 * @Note              Only the interrupts are stopped: a byte already handed to DR is still
 *                    shifted out and TE and UE are left untouched, so the peripheral keeps
 *                    running. Poll USART_FLAG_TC before clearing UE when the last frame has
 *                    to leave the wire first. A NULL/invalid handle or port returns STATUS_INVALID_PARAM and
 *                    changes nothing.
 */
Status_t USART_CloseTransmission(USART_Handle_t *usart_handle);

/*********************************************************************
 * @fn                USART_CloseReception
 *
 * @brief             Ends an interrupt receive: disables RXNEIE, drops the buffer pointer,
 *                    clears rx_len and returns rx_busy_state to USART_READY. Call it from the
 *                    ISR at the end of a transfer, or from the application to abort one.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         usart_handle: handle whose reception is being closed
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL handle or port
 *
 * @Note              Only the interrupt is stopped: a byte that already reached DR stays in
 *                    it and UE is left untouched, so a later USART_ReceiveData would return
 *                    that leftover byte. A NULL/invalid handle or port returns STATUS_INVALID_PARAM and
 *                    changes nothing.
 */
Status_t USART_CloseReception(USART_Handle_t *usart_handle);

/*********************************************************************
 * @fn                USART_DMAEnable
 *
 * @brief             Enables or disables the USART DMA requests for
 *                    receive (DMAR) and transmit (DMAT) in CR3.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 * @param[in]         rx_enable: ENABLE sets DMAR, DISABLE clears it; any other value is rejected
 * @param[in]         tx_enable: ENABLE sets DMAT, DISABLE clears it; any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL/invalid port or
 *                    invalid rx_enable/tx_enable
 *
 * @Note              Use with an external DMA driver; this driver does not
 *                    own DMA. A NULL port is ignored.
 */
Status_t USART_DMAEnable(USART_RegDef_t *usart_regs, uint8_t rx_enable, uint8_t tx_enable);

/*********************************************************************
 * @fn                USART_AdvancedConfig
 *
 * @brief             Selects one advanced operating mode: LIN, SmartCard or
 *                    IrDA. Every other advanced mode is switched off first,
 *                    so only one of them is active at a time.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 * @param[in]         mode: one of USART_ADVANCE_*
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL port or
 *                    invalid mode.
 *
 * @Note              LIN, SmartCard and IrDA need their own bit fields
 *                    beyond what this helper sets; the caller must
 *                    program the rest (break length, SmartCard
 *                    prescaler, IrDA baud) before enabling.
 *                    Multiprocessor mute mode is USART_MultiprocessorWakeup.
 */
Status_t USART_AdvancedConfig(USART_RegDef_t *usart_regs, uint8_t mode);

/*********************************************************************
 * @fn                USART_LINBreakDetectEnable
 *
 * @brief             Enables or disables the LIN break detection
 *                    interrupt (LBDIE in CR2). Blocking.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 * @param[in]         enable: ENABLE arms LBDIE, DISABLE clears it; any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              The LBD flag is reported through
 *                    USART_ApplicationEventCallback (USART_EVENT_LBD).
 */
Status_t USART_LINBreakDetectEnable(USART_RegDef_t *usart_regs, uint8_t enable);

/*********************************************************************
 * @fn                USART_SmartCardMode
 *
 * @brief             Enables or disables SmartCard mode (SCEN in CR3).
 *                    Blocking.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 * @param[in]         enable: ENABLE turns SmartCard mode on, DISABLE turns it off;
 *                    any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              SmartCard mode requires 9-bit word length, 1.5 stop
 *                    bits and parity enabled; program those first.
 */
Status_t USART_SmartCardMode(USART_RegDef_t *usart_regs, uint8_t enable);

/*********************************************************************
 * @fn                USART_IRDAMode
 *
 * @brief             Enables or disables IrDA mode (IREN in CR3).
 *                    Blocking.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 * @param[in]         enable: ENABLE turns IrDA on, DISABLE turns it off; any other value
 *                    is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              IrDA mode requires 8-bit word length, no parity,
 *                    and the low-power IrDA transceiver on the pins.
 */
Status_t USART_IRDAMode(USART_RegDef_t *usart_regs, uint8_t enable);

/*********************************************************************
 * @fn                USART_MultiprocessorWakeup
 *
 * @brief             Enables or disables multiprocessor wake-up (RWU in CR1).
 *                    When set, the USART enters mute mode and wakes on
 *                    address match or idle line depending on WAKE.
 *                    Blocking.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 * @param[in]         enable: ENABLE enters mute mode, DISABLE leaves it; any other value
 *                    is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              Wake-up method is selected by the WAKE bit of CR1
 *                    (address mark or idle line).
 */
Status_t USART_MultiprocessorWakeup(USART_RegDef_t *usart_regs, uint8_t enable);

/*********************************************************************
 * @fn                USART_LINBreakLengthConfig
 *
 * @brief             Selects the LIN break detection length: 10 or 11 bit times (LBDL in CR2).
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 * @param[in]         length: 0 for a 10-bit break, 1 for an 11-bit break
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port or a length above 1
 *
 * @Note              Only meaningful with LIN mode enabled (USART_AdvancedConfig); the detection
 *                    itself is armed with USART_LINBreakDetectEnable.
 */
Status_t USART_LINBreakLengthConfig(USART_RegDef_t *usart_regs, uint8_t length);

/*********************************************************************
 * @fn                USART_GuardTimeConfig
 *
 * @brief             Writes the guard time (GT[7:0] of GTPR), the SmartCard guard time in baud
 *                    clocks that follows each frame. Blocking.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 * @param[in]         guard_time: guard time in baud clock periods, 0 to 255
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port
 *
 * @Note              GTPR is shared with the prescaler (USART_PrescalerConfig); the two fields do
 *                    not overlap.
 */
Status_t USART_GuardTimeConfig(USART_RegDef_t *usart_regs, uint8_t guard_time);

/*********************************************************************
 * @fn                USART_PrescalerConfig
 *
 * @brief             Writes the IrDA/SmartCard prescaler (PSC[7:0] of GTPR), which divides the
 *                    USART clock before the IrDA or SmartCard logic. Blocking.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 * @param[in]         prescaler: 0 to 255, the PSC field
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port
 *
 * @Note              IrDA usually needs the prescaler that produces the 3/16 bit time of the
 *                    transceiver; see the reference manual for the value. GTPR is shared with the
 *                    guard time.
 */
Status_t USART_PrescalerConfig(USART_RegDef_t *usart_regs, uint8_t prescaler);

/*
 * IRQ Configuration and ISR handling
 */

/*********************************************************************
 * @fn                USART_IRQHandling
 *
 * @brief             Handles one USART interrupt: TC closes a finished transmit, TXE feeds
 *                    the next byte, RXNE fills the receive buffer, CTS, IDLE and a line
 *                    break are reported, ORE is reported while RXNEIE is set, and PE and the
 *                    line errors are reported while EIE is set. Called from the application
 *                    ISR, so it stays short and never blocks.
 *
 * @param[in]         usart_handle: handle of the USART instance that raised the interrupt
 *
 * @return            None
 *
 * @Note              A flag is only acted upon when its enable bit is set, so a stray flag
 *                    cannot start or disturb a transfer. PE/FE/NE/ORE are sampled from SR before
 *                    any DR read and reported through the callback; if the receive path did not
 *                    read DR, the handler clears the error flags with the SR-then-DR sequence
 *                    so an EIE-only error cannot re-enter the ISR forever (this discards the
 *                    pending data). IDLE is cleared the same way when RXNE did not consume DR.
 *                    LBD is only reported while LBDIE is armed and is cleared before reporting.
 *                    A NULL handle or port is ignored.
 */
void USART_IRQHandling(USART_Handle_t *usart_handle);

/*
 * Application Callback
 */

/*********************************************************************
 * @fn                USART_ApplicationEventCallback
 *
 * @brief             Weak hook the driver calls at the end of an interrupt transfer and on
 *                    an idle line, a CTS change or a line error. The default body is empty;
 *                    the application implements its own version with the same name to
 *                    receive the events. Runs in interrupt context.
 *
 * @param[in]         usart_handle: handle of the USART instance that raised the event
 * @param[in]         event: event from @USART_EVENTS
 *
 * @return            None
 *
 * @Note              Keep the body short, it is called from the USART ISR.
 */
void USART_ApplicationEventCallback(USART_Handle_t *usart_handle, uint8_t event);

/*********************************************************************
 * @fn                USART_RegisterEventCallback
 *
 * @brief             Registers a per-handle event callback with its user context.
 *                    Pass NULL to fall back to the weak USART_ApplicationEventCallback.
 *                    The callback runs in ISR context and must be short and ISR-safe.
 *
 * @param[in]         usart_handle: handle with a valid USART instance
 * @param[in]         callback: callback, or NULL to use the weak callback
 * @param[in]         user_context: context passed first to callback
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid handle
 */
Status_t USART_RegisterEventCallback(USART_Handle_t *usart_handle,
	USART_EventCallback_t callback, void *user_context);

/*********************************************************************
 * @fn                USART_ClearFlag
 *
 * @brief             Clears the requested flags in SR through the shared ClearFlag primitive.
 *                    RXNE and TXE clear on a DR access, so they are masked out here. Blocking,
 *                    no interrupt involvement.
 *
 * @param[in]         usart_regs: base address of the USART peripheral (USART1 ... USART6)
 * @param[in]         flag: USART_FLAG_* mask to clear, several flags may be ORed
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port
 *
 * @Note              The write-0 flags are PE, FE, NE, IDLE, TC, CTS and LBD. ORE and the
 *                    frame errors also clear on the read of DR, see USART_ClearOREFlag.
 */
Status_t USART_ClearFlag(USART_RegDef_t *usart_regs, uint32_t flag);

/*********************************************************************
 * @fn                USART_ClearOREFlag
 *
 * @brief             Clears ORE by reading SR and then DR, the sequence the reference manual
 *                    requires. Blocking, no interrupt involvement.
 *
 * @param[in]         usart_regs: base address of the USART peripheral
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              ORE means a received byte was overwritten before it was read, so the
 *                    read of DR discards the byte that is still in it; the overwritten one is
 *                    lost either way. USART_IRQHandling uses this sequence when no receive path
 *                    consumed DR so that an EIE-only error cannot re-enter the ISR forever, and
 *                    an application may also call it directly. The same sequence clears PE, FE
 *                    and NE; only TC, CTS and LBD are cleared by writing 0, which is what the
 *                    common ClearFlag does, and RXNE and TXE clear on a DR access. A NULL port
 *                    returns STATUS_INVALID_PARAM and is ignored.
 */
Status_t USART_ClearOREFlag(USART_RegDef_t *usart_regs);

#endif /* INC_STM32F446XX_USART_DRIVER_H_ */
