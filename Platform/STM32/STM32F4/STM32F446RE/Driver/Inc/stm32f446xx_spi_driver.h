/**
 * @file    stm32f446xx_spi_driver.h
 * @brief   STM32F446RE SPI driver interface.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_SPI_DRIVER_H_
#define INC_STM32F446XX_SPI_DRIVER_H_

#include "stm32f446xx.h"

/*
 * @SPI_DEVICE_MODE
 * SPI device mode configuration macros
 */

#define SPI_DEVICE_MODE_MASTER		1
#define SPI_DEVICE_MODE_SLAVE		0

/*
 * @SPI_BUS_CONFIG
 * SPI bus configuration macros: FD is full duplex, HD_RX and HD_TX are the two directions of
 * bidirectional mode (BIDIMODE with BIDIOE cleared or set), SIMPLEX_RXONLY drives the full
 * duplex hardware as receive only (BIDIMODE = 0, RXONLY = 1)
 */

#define SPI_BUS_CONFIG_FD					1
#define SPI_BUS_CONFIG_HD_RX				2
#define SPI_BUS_CONFIG_HD_TX				3
#define SPI_BUS_CONFIG_SIMPLEX_RXONLY		4

/*
 * @SPI_SCLK_SPEED
 * SPI serial clock speed configuration macros
 */

#define SPI_SCLK_SPEED_DIV2			0
#define SPI_SCLK_SPEED_DIV4			1
#define SPI_SCLK_SPEED_DIV8			2
#define SPI_SCLK_SPEED_DIV16		3
#define SPI_SCLK_SPEED_DIV32		4
#define SPI_SCLK_SPEED_DIV64		5
#define SPI_SCLK_SPEED_DIV128		6
#define SPI_SCLK_SPEED_DIV256		7

/*
 * @data_frame_format
 * SPI data frame format configuration macros
 */

#define SPI_DFF_8BITS		0
#define SPI_DFF_16BITS		1

/*
 * @clock_polarity
 * SPI Clock polarity configuration macros
 */

#define SPI_CPOL_HIGH		1
#define SPI_CPOL_LOW		0

/*
 * @clock_phase
 * SPI Clock phase configuration macros
 */

#define SPI_CPHA_HIGH		1
#define SPI_CPHA_LOW		0

/*
 * @software_slave_management
 * SPI Software slave management configuration macros
 */

#define SPI_SSM_EN		1
#define SPI_SSM_DI		0

/*
 * @SPI_FLAGS
 * SPI related status flag definitions, each one for GetFlagStatus
 */

#define SPI_TXE_FLAG		(1U << SPI_SR_TXE)
#define SPI_RXNE_FLAG		(1U << SPI_SR_RXNE)
#define SPI_BUSY_FLAG		(1U << SPI_SR_BSY)
#define SPI_OVR_FLAG		(1U << SPI_SR_OVR)

/*
 * @SPI_TIMEOUT
 * Poll budget of every blocking wait in this driver, counted in SR reads: the driver owns no
 * time base, so a wait spends a counted number of polls instead of a number of milliseconds
 */

#define SPI_TIMEOUT_LOOPS		1000000U

/*
 * @SPI_STATES
 * SPI application states
 */

#define SPI_READY			0
#define SPI_BUSY_IN_RX		1
#define SPI_BUSY_IN_TX		2

/*
 * @SPI_EVENTS
 * Events the driver reports through SPI_ApplicationEventCallback: the end of a transmit and the
 * end of a receive. SPI_EVENT_OVR_ERR is reported only when the application has armed ERRIE in
 * CR2 itself, because the driver arms no error interrupt: a still-set MODF, CRCERR or FRE would
 * otherwise hold the interrupt line asserted. Arming ERRIE therefore makes the application the
 * owner of every error flag that SPI_IRQHandling does not clear: the handler clears OVR (a read
 * of DR followed by a read of SR) and leaves MODF, CRCERR, FRE and UDR to the application, which
 * has to clear them with the sequence the reference manual gives for the flag it armed ERRIE
 * for. Without ERRIE the application detects an overrun by polling SPI_OVR_FLAG and clears it
 * with SPI_ClearOVRFlag. CRC, MODF, FRE and UDR are never reported
 */

#define SPI_EVENT_TX_CMPLT		1
#define SPI_EVENT_RX_CMPLT		2
#define SPI_EVENT_OVR_ERR		3

/*
 * Configuration structure for SPIx peripheral
 */
typedef struct
{
	uint8_t	device_mode;							// Possible values from @SPI_DEVICE_MODE
	uint8_t	bus_config;								// Possible values from @SPI_BUS_CONFIG
	uint8_t	sclk_speed;								// Possible values from @SPI_SCLK_SPEED
	uint8_t	data_frame_format;						// Possible values from @data_frame_format
	uint8_t	clock_polarity;							// Possible values from @clock_polarity
	uint8_t	clock_phase;							// Possible values from @clock_phase
	uint8_t	software_slave_management;				// Possible values from @software_slave_management
}SPI_Config_t;

typedef struct SPI_Handle_t SPI_Handle_t;

/*
 * @SPI_CALLBACK_T
 * Per-handle event callback. Runs in ISR context; the user context is passed
 * first. The callback must be short and ISR-safe and must defer task work.
 */
typedef void (*SPI_EventCallback_t)(void *user_context, SPI_Handle_t *spi_handle, uint8_t event);

/*
 * Handle structure for SPIx peripheral
 */
struct SPI_Handle_t
{
	SPI_RegDef_t	*spi_regs; // SPIx base address (SPI1 ... SPI4)
	SPI_Config_t	config; // Device mode, bus config, SCLK speed, DFF, CPOL, CPHA, SSM
	uint8_t reserved_0; // explicit padding before the pointer fields
	uint8_t *tx_buffer; // TX buffer, held by the driver during an IT transfer
	uint8_t *rx_buffer; // RX buffer, held by the driver during an IT transfer
	uint32_t tx_len; // Bytes left to transmit, 0 when idle
	uint32_t rx_len; // Bytes left to receive, 0 when idle
	uint8_t tx_state; // SPI_READY or SPI_BUSY_IN_TX, see @SPI_STATES
	uint8_t rx_state; // SPI_READY or SPI_BUSY_IN_RX, see @SPI_STATES
	uint8_t reserved_1[2]; // explicit tail padding, not used
	SPI_EventCallback_t	event_callback; // Optional per-handle event callback
	void *user_context; // Opaque context passed to event_callback
};

/******************************************************************************************
 *									APIs supported by this driver
 *	 For more information about the APIs check the function definitions
******************************************************************************************/

/*
 * Peripheral Clock setup
 */

/*********************************************************************
 * @fn                SPI_PeripheralClockControl
 *
 * @brief             Enables or disables the clock of SPIx in the RCC enable register: SPI1
 *                    and SPI4 hang on APB2, SPI2 and SPI3 on APB1. The clock must be running
 *                    before any register of the peripheral is written. Blocking. A thin wrapper
 *                    over PeripheralClockControl through PERIPHERAL_CLOCK_CONTROL, so the clock table
 *                    stays private to this driver.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral (SPI1 ... SPI4)
 * @param[in]         enable: ENABLE sets the peripheral clock, DISABLE clears it
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid SPI
 *                    instance or enable other than ENABLE/DISABLE
 *
 * @Note              An spi_regs outside SPI1 ... SPI4 has no row in the clock table, so it returns
 *                    STATUS_INVALID_PARAM: only those four instances have a clock enable bit. The
 *                    peripheral registers are not reset here, see SPI_DeInit.
 */
Status_t SPI_PeripheralClockControl(SPI_RegDef_t *spi_regs, uint8_t enable);

/*********************************************************************
 * @fn                SPI_Init
 *
 * @brief             Enables the peripheral clock, drops what a previous configuration and a
 *                    previous session left behind (SPE, the whole CR2, I2SMOD, the handle
 *                    states, OVR and a byte the application never read), then builds the whole
 *                    SPI_CR1 image from spi_handle (device mode, bus config, serial clock
 *                    speed, DFF, CPOL, CPHA, SSM) and writes it to CR1 in one store. Blocking.
 *
 * @param[in]         spi_handle: handle with spi_regs, config and the buffer/state fields
 *
 * @return            STATUS_OK when CR1 was written, STATUS_INVALID_PARAM on invalid input,
 *                    STATUS_TIMEOUT when the BSY drain spent SPI_TIMEOUT_LOOPS polls
 *
 * @Note              SPE is left cleared: call SPI_PeripheralControl(spi_regs, ENABLE) after the
 *                    configuration. With SSM = 1 the internal NSS is driven by SSI and SSI is
 *                    set here, because a low internal NSS makes the master see MODF, which
 *                    clears SPE again. CR2 is cleared as a whole, so SSOE and the DMA enables
 *                    belong after this call. A frame that is still on the wire is drained
 *                    first: the drain waits for BSY to fall, bounded by SPI_TIMEOUT_LOOPS. It
 *                    reads SR before SPE is cleared, and
 *                    SPI_ClearOVRFlag drops a stale OVR together with the byte the application
 *                    never read. tx_state, rx_state and the buffer pointers are reset by the two
 *                    close calls, so an interrupted interrupt transfer cannot block the new
 *                    session. A NULL handle or port, or any config field outside its
 *                    macro group, leaves the peripheral untouched and returns STATUS_INVALID_PARAM.
 */
Status_t SPI_Init(SPI_Handle_t *spi_handle);

/*********************************************************************
 * @fn                SPI_TryInit
 *
 * @brief             Non-blocking configuration entry: validates the handle/port/config,
 *                    enables the peripheral clock, checks BSY once, and when the bus is not
 *                    busy performs the same SPE/CR2/I2SMOD/OVR/CR1 reset and configuration as
 *                    SPI_Init without the fixed SPI_TIMEOUT_LOOPS BSY drain. Blocking setup
 *                    only; no waiting loop and no interrupt involvement.
 *
 * @param[in]         spi_handle: handle with spi_regs, config and buffer/state fields
 *
 * @return            STATUS_OK on success; CR1 is written and SPE stays clear,
 *                    STATUS_BUSY when BSY is set (no register content modified, retry later),
 *                    STATUS_INVALID_PARAM on NULL/invalid handle, port or config,
 *                    other driver status if clock enable/register reset fails
 *
 * @Note              The peripheral clock may remain enabled after a BUSY return; register
 *                    content is untouched so a later SPI_TryInit/SPI_Init can retry. Callers with
 *                    a millisecond timeout poll BSY themselves (SPI_GetFlagStatus) and use this
 *                    entry to avoid a hidden poll budget; SPI_Init keeps its existing bounded
 *                    drain behavior for compatibility.
 */
Status_t SPI_TryInit(SPI_Handle_t *spi_handle);

/*********************************************************************
 * @fn                SPI_DeInit
 *
 * @brief             Resets the whole peripheral by setting and clearing its bit in
 *                    RCC->APB1RSTR (SPI2, SPI3) or RCC->APB2RSTR (SPI1, SPI4). Every register
 *                    returns to its reset value; the peripheral clock stays enabled.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral (SPI1 ... SPI4)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid SPI
 *                    instance
 *
 * @Note              The peripheral clock keeps running and a handle that points at spi_regs is not
 *                    touched: tx_state and rx_state keep the value they had, while the registers,
 *                    TXEIE and RXNEIE included, return to their reset value. Close an
 *                    interrupted interrupt transfer with SPI_CloseTransmission or
 *                    SPI_CloseReception, or let the next SPI_Init reset both states, before the
 *                    handle is used again. An spi_regs outside SPI1 ... SPI4 returns STATUS_INVALID_PARAM
 *                    and is not reset.
 */
Status_t SPI_DeInit(SPI_RegDef_t *spi_regs);

/*********************************************************************
 * @fn                SPI_PeripheralControl
 *
 * @brief             Sets or clears SPE in CR1, which enables or disables the peripheral.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral
 * @param[in]         enable: ENABLE sets SPE, DISABLE clears it; any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL/invalid port or
 *                    invalid enable
 *
 * @Note              Clearing SPE while BSY = 1 truncates the frame in progress, so a master
 *                    that has just handed its last byte to DR polls SPI_BUSY_FLAG and waits for
 *                    FLAG_RESET before it clears SPE. A NULL port is ignored.
 */
Status_t SPI_PeripheralControl(SPI_RegDef_t *spi_regs, uint8_t enable);

/*********************************************************************
 * @fn                SPI_SSOEConfig
 *
 * @brief             Sets or clears SSOE in CR2, which lets the peripheral drive the NSS pin
 *                    itself in master mode. Blocking, no interrupt involvement.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral
 * @param[in]         enable: ENABLE sets SSOE, DISABLE clears it; any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              SSOE is only used when SSM = 0 (hardware NSS management). A NULL port is
 *                    ignored.
 */
Status_t SPI_SSOEConfig(SPI_RegDef_t *spi_regs, uint8_t enable);

/*********************************************************************
 * @fn                SPI_SlaveSelect
 *
 * @brief             Drives the internal NSS line through the SSI bit of
 *                    CR1. Only meaningful when software slave management
 *                    is enabled (SSM = 1). In master mode a high SSI keeps
 *                    NSS asserted so the master does not enter MODF; in
 *                    slave mode it selects this slave without an external
 *                    NSS pin. Blocking.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral
 * @param[in]         enable: ENABLE drives SSI high (selected), DISABLE drives
 *                    it low (not selected); any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              Must be called while SPE is cleared, or at least not
 *                    while a frame is on the wire. With SSM = 1 and master
 *                    mode a high SSI must stay set, otherwise MODF is
 *                    detected and the hardware clears SPE; SPI_Init sets it.
 *                    A NULL port is ignored.
 */
Status_t SPI_SlaveSelect(SPI_RegDef_t *spi_regs, uint8_t enable);

/*********************************************************************
 * @fn                SPI_SendData
 *
 * @brief             Blocking transmit of len bytes: waits for TXE before each store to DR.
 *                    With DFF = 1 (16-bit frames) two bytes are packed per store, so len must
 *                    be even and is decremented twice per loop. No interrupt involvement.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral
 * @param[in]         tx_buffer: buffer to transmit, packed byte by byte when DFF = 1
 * @param[in]         len: number of bytes to transmit, must be even while DFF = 1
 *
 * @return            STATUS_OK when all len bytes reached DR, STATUS_INVALID_PARAM on an
 *                    invalid port, buffer, or odd len while DFF = 1, STATUS_TIMEOUT when TXE
 *                    stayed clear for SPI_TIMEOUT_LOOPS polls
 *
 * @Note              With DFF = 1 the frame is built as tx_buffer[0] in the low byte and
 *                    tx_buffer[1] in the high byte of DR, the layout a little-endian 16-bit access
 *                    to that pair would produce, so the peripheral shifts tx_buffer[1] out first;
 *                    the pair does not have to be 2-byte aligned. SPE is not touched and BSY is not
 *                    polled after the last byte, so the caller closes the frame itself: wait for
 *                    SPI_BUSY_FLAG to read FLAG_RESET before clearing SPE, otherwise the last frame
 *                    is truncated. Each byte waits for TXE under SPI_TIMEOUT_LOOPS, so a
 *                    peripheral that never flags the empty buffer reports instead of hanging.
 */
Status_t SPI_SendData(SPI_RegDef_t *spi_regs, uint8_t *tx_buffer, uint32_t len);

/*********************************************************************
 * @fn                SPI_ReceiveData
 *
 * @brief             Blocking receive of len bytes: waits for RXNE before each read of DR.
 *                    With DFF = 1 (16-bit frames) two bytes are unpacked per read, so len
 *                    must be even and is decremented twice per loop. No interrupt involvement.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral
 * @param[in]         rx_buffer: destination buffer, unpacked byte by byte when DFF = 1
 * @param[in]         len: number of bytes to receive, must be even while DFF = 1
 *
 * @return            STATUS_OK when all len bytes were read, STATUS_INVALID_PARAM on an
 *                    invalid port, buffer, or odd len while DFF = 1, STATUS_TIMEOUT when RXNE
 *                    stayed clear for SPI_TIMEOUT_LOOPS polls
 *
 * @Note              With DFF = 1 the received frame is unpacked as rx_buffer[0] = DR[7:0] and
 *                    rx_buffer[1] = DR[15:8], the layout a little-endian 16-bit store would
 *                    produce, so the byte that arrived first is rx_buffer[1]. In full duplex the
 *                    caller has to write dummy bytes to generate the clock, otherwise RXNE never
 *                    becomes set. Each byte waits for RXNE under SPI_TIMEOUT_LOOPS, so a
 *                    missing clock reports instead of hanging.
 */
Status_t SPI_ReceiveData(SPI_RegDef_t *spi_regs, uint8_t *rx_buffer, uint32_t len);

/*********************************************************************
 * @fn                SPI_GetFlagStatus
 *
 * @brief             Reads one SPI status flag (TXE, RXNE, BSY, OVR) through the shared
 *                    GetFlagStatus primitive. Blocking, no interrupt involvement.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral (SPI1 ... SPI4)
 * @param[in]         flag: SPI_*_FLAG mask to test; the shared primitive returns FLAG_SET
 *                    when any selected bit is set
 *
 * @return            FLAG_SET when any selected flag bit is set, FLAG_RESET otherwise
 *                    (including NULL/invalid port or zero flag)
 *
 * @Note              Read-only polling helper for callers with their own millisecond deadline.
 *                    It does not wait, clear flags, or touch interrupt enables.
 */
uint8_t SPI_GetFlagStatus(SPI_RegDef_t *spi_regs, uint32_t flag);

/*********************************************************************
 * @fn                SPI_TryWriteFrame
 *
 * @brief             Non-blocking single-frame transmit attempt: if TXE is set, loads one
 *                    frame from data into DR and reports buffer bytes consumed (1 for DFF=0,
 *                    2 for DFF=1). No waiting, no interrupt involvement.
 *
 * @param[in]         spi_handle: handle with valid spi_regs and config
 * @param[in]         data: frame bytes to load into DR
 * @param[in]         length: bytes available in data; at least one frame width, non-zero
 * @param[out]        consumed: bytes loaded into DR; written only on STATUS_OK
 *
 * @return            STATUS_OK when one frame was loaded into DR,
 *                    STATUS_BUSY when TXE is not set (retry later),
 *                    STATUS_INVALID_PARAM on NULL/invalid handle, port, data or consumed
 *                    output, zero length, or length smaller than one frame
 *
 * @Note              The peripheral must be enabled (SPE=1). This helper does not wait for
 *                    BSY or check OVR; polling callers handle completion/error with
 *                    SPI_GetFlagStatus and SPI_ClearOVRFlag. Frame width and byte layout
 *                    follow SPI_SendData.
 */
Status_t SPI_TryWriteFrame(SPI_Handle_t *spi_handle, const uint8_t *data,
	uint32_t length, uint32_t *consumed);

/*********************************************************************
 * @fn                SPI_TryReadFrame
 *
 * @brief             Non-blocking single-frame receive attempt: if RXNE is set, reads one
 *                    frame from DR and reports buffer bytes stored (1 for DFF=0, 2 for
 *                    DFF=1). OVR is cleared by the DR-then-SR sequence and reported as
 *                    STATUS_ERROR without overwriting caller data or received output. No
 *                    waiting, no interrupt involvement.
 *
 * @param[in]         spi_handle: handle with valid spi_regs and config
 * @param[out]        data: destination buffer for the unpacked frame
 * @param[in]         capacity: bytes available in data; at least one frame width, non-zero
 * @param[out]        received: bytes stored; written only on STATUS_OK
 *
 * @return            STATUS_OK when one frame was read into data,
 *                    STATUS_BUSY when RXNE is not set (retry later),
 *                    STATUS_ERROR when OVR was set; the overrun condition is cleared and
 *                    the received byte discarded without publishing data/count,
 *                    STATUS_INVALID_PARAM on NULL/invalid handle, port, data or received
 *                    output, zero capacity, or capacity smaller than one frame
 *
 * @Note              The peripheral must be enabled (SPE=1). The caller owns reporting the
 *                    error; data and received are not modified on non-OK statuses.
 */
Status_t SPI_TryReadFrame(SPI_Handle_t *spi_handle, uint8_t *data,
	uint32_t capacity, uint32_t *received);

/*********************************************************************
 * @fn                SPI_SendDataIT
 *
 * @brief             Non-blocking transmit: stores the buffer and length in the handle, marks
 *                    tx_state as SPI_BUSY_IN_TX and enables TXEIE, so the TXE interrupt sends
 *                    the bytes one by one. Returns the previous state.
 *
 * @param[in]         spi_handle: handle of the SPI instance to transmit with
 * @param[in]         tx_buffer: buffer to transmit, kept by the driver until the last byte
 * @param[in]         len: number of bytes to transmit, must be even while DFF = 1
 *
 * @return            STATUS_OK when the interrupt transmit started, STATUS_BUSY when a
 *                    transmit is already active, STATUS_INVALID_PARAM on invalid handle,
 *                    port, buffer, length, or partial frame, or another STATUS_* from
 *                    enabling the interrupt.
 *
 * @Note              With DFF = 1 the bytes are packed in pairs the way SPI_SendData documents
 *                    it. SPI_EVENT_TX_CMPLT means the last frame was handed to DR (the transmit
 *                    buffer is empty), not that the wire is idle: an application that wants to
 *                    disable the peripheral must poll SPI_BUSY_FLAG first, because clearing SPE
 *                    while BSY = 1 truncates that last frame.
 */
Status_t SPI_SendDataIT(SPI_Handle_t *spi_handle, uint8_t *tx_buffer, uint32_t len);

/*********************************************************************
 * @fn                SPI_ReceiveDataIT
 *
 * @brief             Non-blocking receive: stores the buffer and length in the handle, marks
 *                    rx_state as SPI_BUSY_IN_RX and enables RXNEIE, so the RXNE interrupt
 *                    moves the bytes one by one. Returns the previous state.
 *
 * @param[in]         spi_handle: handle of the SPI instance to receive with
 * @param[in]         rx_buffer: destination buffer, kept by the driver until the last byte
 * @param[in]         len: number of bytes to receive, must be even while DFF = 1
 *
 * @return            STATUS_OK when the interrupt receive started, STATUS_BUSY when a
 *                    receive is already active, STATUS_INVALID_PARAM on invalid handle,
 *                    port, buffer, length, or partial frame, or another STATUS_* from
 *                    enabling the interrupt.
 *
 * @Note              With DFF = 1 the bytes are unpacked in pairs the way SPI_ReceiveData
 *                    documents it. In full duplex the application has to keep the clock running
 *                    with its own writes to DR, otherwise RXNE never becomes set and the
 *                    reception stays open until SPI_CloseReception.
 */
Status_t SPI_ReceiveDataIT(SPI_Handle_t *spi_handle, uint8_t *rx_buffer, uint32_t len);

/*********************************************************************
 * @fn                SPI_Transfer
 *
 * @brief             Full-duplex interrupt transfer: transmits tx_len bytes
 *                    from tx_buffer and receives the same number of bytes
 *                    into rx_buffer at the same time. SPI is naturally
 *                    full-duplex, so every byte clocked out is matched by
 *                    one byte clocked in. Both tx_state and rx_state move to
 *                    busy; each direction closes independently and reports
 *                    its own completion event through
 *                    SPI_ApplicationEventCallback. Use tx_buffer == NULL
 *                    for receive-only (MOSI still clocks, data discarded)
 *                    or rx_buffer == NULL for transmit-only (MISO data is
 *                    not read, OVR may appear).
 *                    Blocking setup only: the actual bytes move in the ISR.
 *
 * @param[in]         spi_handle: handle of the SPI instance
 * @param[in]         tx_buffer: bytes to transmit, or NULL for RX-only
 * @param[in]         rx_buffer: bytes to receive into, or NULL for TX-only
 * @param[in]         len: number of bytes to transfer in each direction
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL handle or
 *                    port, on a length of 0, when both buffers are NULL, or if
 *                    either direction is already busy.
 *
 * @Note              The caller must keep both buffers alive until the
 *                    matching completion callback fires. The DFF setting in
 *                    the handle decides 8-bit or 16-bit frames; len counts
 *                    bytes regardless.
 */
Status_t SPI_Transfer(SPI_Handle_t *spi_handle, uint8_t *tx_buffer, uint8_t *rx_buffer, uint32_t len);

/*********************************************************************
 * @fn                SPI_CloseTransmission
 *
 * @brief             Ends an interrupt transmit: disables TXEIE, drops the buffer pointer,
 *                    clears tx_len and returns tx_state to SPI_READY. Call it from the ISR at
 *                    the end of a transfer, or from the application to abort one. Blocking.
 *
 * @param[in]         spi_handle: handle whose transmission is being closed
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL handle or port
 *
 * @Note              Only the interrupt is stopped: bytes already handed to DR are still shifted
 *                    out and SPE is left untouched, so the peripheral stays enabled. To end the
 *                    traffic on the wire as well, wait for SPI_BUSY_FLAG to read FLAG_RESET and
 *                    then clear SPE with SPI_PeripheralControl. A NULL handle or port returns
 *                    STATUS_INVALID_PARAM and changes nothing.
 */
Status_t SPI_CloseTransmission(SPI_Handle_t *spi_handle);

/*********************************************************************
 * @fn                SPI_CloseReception
 *
 * @brief             Ends an interrupt reception: disables RXNEIE, drops the buffer pointer,
 *                    clears rx_len and returns rx_state to SPI_READY. Call it from the ISR at
 *                    the end of a transfer, or from the application to abort one. Blocking.
 *
 * @param[in]         spi_handle: handle whose reception is being closed
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL handle or port
 *
 * @Note              Only the interrupt is stopped: a byte that already reached DR stays in it
 *                    and SPE is left untouched, so the peripheral stays enabled and a later
 *                    SPI_ReceiveData would return that leftover byte. A NULL handle or port
 *                    returns STATUS_INVALID_PARAM and changes nothing.
 */
Status_t SPI_CloseReception(SPI_Handle_t *spi_handle);

/*********************************************************************
 * @fn                SPI_DMAEnable
 *
 * @brief             Enables or disables the SPI DMA requests for receive
 *                    (RXDMAEN) and transmit (TXDMAEN) in CR2. Blocking.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral
 * @param[in]         rx_enable: ENABLE sets RXDMAEN, DISABLE clears it; any other value is rejected
 * @param[in]         tx_enable: ENABLE sets TXDMAEN, DISABLE clears it; any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL/invalid port or
 *                    invalid rx_enable/tx_enable
 *
 * @Note              Use with an external DMA driver; this driver does not
 *                    own DMA. A NULL port is ignored.
 */
Status_t SPI_DMAEnable(SPI_RegDef_t *spi_regs, uint8_t rx_enable, uint8_t tx_enable);

/*********************************************************************
 * @fn                SPI_SetCRCPolynomial
 *
 * @brief             Writes the CRC polynomial register (CRCPR). The 16-bit polynomial is what
 *                    the CRC engine shifts the data through while CRCEN is set. Blocking.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral (SPI1 ... SPI4)
 * @param[in]         polynomial: CRC polynomial, 0 to 0xFFFF
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port or a polynomial above
 *                    0xFFFF
 *
 * @Note              CRCPR is 16 bits wide; a longer value would be truncated into a different
 *                    polynomial. The register resets to 0x07 and the polynomial is a protocol
 *                    choice, so this driver does not assume one.
 */
Status_t SPI_SetCRCPolynomial(SPI_RegDef_t *spi_regs, uint32_t polynomial);

/*********************************************************************
 * @fn                SPI_CRCConfig
 *
 * @brief             Configures the hardware CRC: enables/disables CRC
 *                    calculation (CRCEN) and sets the next frame as
 *                    CRC (CRCNEXT). Blocking.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral
 * @param[in]         enable: ENABLE turns CRC on, DISABLE turns it off; any other value is rejected
 * @param[in]         next_frame_as_crc: ENABLE or DISABLE; ENABLE marks the next frame as CRC
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL/invalid port or
 *                    invalid enable/next_frame_as_crc
 *
 * @Note              CRCEN and CRCNEXT are CR1 bits on the STM32F446; CR2 has no CRC control.
 *                    The polynomial is written with SPI_SetCRCPolynomial, and CRC is only valid
 *                    for full-duplex master mode. A NULL port is ignored.
 */
Status_t SPI_CRCConfig(SPI_RegDef_t *spi_regs, uint8_t enable, uint8_t next_frame_as_crc);

/*********************************************************************
 * @fn                SPI_TIMode
 *
 * @brief             Enables or disables TI serial frame mode (FRF in CR2).
 *                    Blocking.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral
 * @param[in]         enable: ENABLE selects TI mode, DISABLE selects Motorola mode; any other
 *                    value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL/invalid port or
 *                    invalid enable
 *
 * @Note              TI mode must be configured while SPE is cleared.
 *                    A NULL port is ignored.
 */
Status_t SPI_TIMode(SPI_RegDef_t *spi_regs, uint8_t enable);

/*********************************************************************
 * @fn                SPI_IRQHandling
 *
 * @brief             Handles one SPI interrupt: TXE with TXEIE and RXNE with RXNEIE move the
 *                    next byte of an interrupt transfer, OVR with ERRIE reports the overrun.
 *                    Called from the application ISR, so it stays short and never blocks.
 *
 * @param[in]         handle: handle of the SPI instance that raised the interrupt
 *
 * @return            None
 *
 * @Note              A flag is only acted upon when its enable bit is set, so a stray flag
 *                    cannot start or disturb a transfer. The OVR branch runs only while the
 *                    application keeps ERRIE armed, and it clears OVR before it reports it; MODF,
 *                    CRCERR, FRE and UDR are never cleared here, see @SPI_EVENTS. A NULL handle
 *                    or port is ignored.
 */
void SPI_IRQHandling(SPI_Handle_t *handle);

/*********************************************************************
 * @fn                SPI_ApplicationEventCallback
 *
 * @brief             Weak hook called by the driver at the end of an interrupt transfer or on
 *                    an overrun error. The default body is empty; the application implements
 *                    its own version with the same name to receive the events. Runs in
 *                    interrupt context.
 *
 * @param[in]         spi_handle: handle of the SPI instance that raised the event
 * @param[in]         event: event from @SPI_EVENTS (SPI_EVENT_TX_CMPLT, SPI_EVENT_RX_CMPLT,
 *                    SPI_EVENT_OVR_ERR)
 *
 * @return            None
 *
 * @Note              Keep the body short, it is called from the SPI ISR.
 */
void SPI_ApplicationEventCallback(SPI_Handle_t *spi_handle, uint8_t event);

/*********************************************************************
 * @fn                SPI_RegisterEventCallback
 *
 * @brief             Registers a per-handle event callback with its user context.
 *                    Pass NULL to fall back to the weak SPI_ApplicationEventCallback.
 *                    The callback runs in ISR context and must be short and ISR-safe.
 *
 * @param[in]         spi_handle: handle with a valid SPI instance
 * @param[in]         callback: callback, or NULL to use the weak callback
 * @param[in]         user_context: context passed first to callback
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid handle
 */
Status_t SPI_RegisterEventCallback(SPI_Handle_t *spi_handle, SPI_EventCallback_t callback,
	void *user_context);

/*********************************************************************
 * @fn                SPI_ClearFlag
 *
 * @brief             Clears the requested flags in SR through the shared ClearFlag primitive.
 *                    OVR is cleared by reading DR then SR, so it is masked out here and
 *                    SPI_ClearOVRFlag does that sequence instead. Blocking, no interrupt
 *                    involvement.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral (SPI1 ... SPI4)
 * @param[in]         flag: SPI_FLAG_* mask to clear, several flags may be ORed
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port
 *
 * @Note              TXE, RXNE and BSY are driven by the hardware and ignore the write; MODF,
 *                    CRCERR and FRE clear on a read of SR instead.
 */
Status_t SPI_ClearFlag(SPI_RegDef_t *spi_regs, uint32_t flag);

/*********************************************************************
 * @fn                SPI_ClearOVRFlag
 *
 * @brief             Clears OVR in SR by reading DR and then SR, the sequence the reference
 *                    manual requires. Blocking, no interrupt involvement.
 *
 * @param[in]         spi_regs: base address of the SPI peripheral
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              Reading DR discards the last received byte, so the application loses one
 *                    byte of the frame by design. A NULL port is ignored.
 */
Status_t SPI_ClearOVRFlag(SPI_RegDef_t *spi_regs);

#endif /* INC_STM32F446XX_SPI_DRIVER_H_ */
