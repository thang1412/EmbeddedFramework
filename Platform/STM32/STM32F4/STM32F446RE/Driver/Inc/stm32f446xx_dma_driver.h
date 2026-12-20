/**
 * @file    stm32f446xx_dma_driver.h
 * @brief   STM32F446RE DMA driver interface.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_DMA_DRIVER_H_
#define INC_STM32F446XX_DMA_DRIVER_H_

#include "stm32f446xx.h"

/*
 * @DMA_STREAM_NUMBERS
 * DMA streams 0-7
 */
#define DMA_STREAM_0		0
#define DMA_STREAM_1		1
#define DMA_STREAM_2		2
#define DMA_STREAM_3		3
#define DMA_STREAM_4		4
#define DMA_STREAM_5		5
#define DMA_STREAM_6		6
#define DMA_STREAM_7		7

/*
 * @DMA_CHANNEL_SELECT
 * Channel selection bits CHSEL[2:0] in SxCR (0-7 map to different peripheral requests)
 */
#define DMA_CHANNEL_0		0
#define DMA_CHANNEL_1		1
#define DMA_CHANNEL_2		2
#define DMA_CHANNEL_3		3
#define DMA_CHANNEL_4		4
#define DMA_CHANNEL_5		5
#define DMA_CHANNEL_6		6
#define DMA_CHANNEL_7		7

/*
 * @DMA_PRIORITY
 * Stream priority level PL[1:0] in SxCR
 */
#define DMA_PRIORITY_LOW			0
#define DMA_PRIORITY_MEDIUM			1
#define DMA_PRIORITY_HIGH			2
#define DMA_PRIORITY_VERY_HIGH		3

/*
 * @DMA_DATA_DIRECTION
 * Data transfer direction DIR[1:0] in SxCR
 */
#define DMA_DIR_PERIPH_TO_MEM		0
#define DMA_DIR_MEM_TO_PERIPH		1
#define DMA_DIR_MEM_TO_MEM			2

/*
 * @DMA_CIRCULAR_MODE
 * Circular mode enable CIRC in SxCR
 */
#define DMA_CIRCULAR_DISABLE		0
#define DMA_CIRCULAR_ENABLE			1

/*
 * @DMA_PERIPHERAL_INC
 * Peripheral increment mode PINC in SxCR
 */
#define DMA_PINC_DISABLE		0
#define DMA_PINC_ENABLE			1

/*
 * @DMA_MEMORY_INC
 * Memory increment mode MINC in SxCR
 */
#define DMA_MINC_DISABLE		0
#define DMA_MINC_ENABLE			1

/*
 * @DMA_PERIPHERAL_DATA_SIZE
 * Peripheral data size PSIZE[1:0] in SxCR
 */
#define DMA_PDATAALIGN_BYTE			0
#define DMA_PDATAALIGN_HALFWORD		1
#define DMA_PDATAALIGN_WORD			2

/*
 * @DMA_MEMORY_DATA_SIZE
 * Memory data size MSIZE[1:0] in SxCR
 */
#define DMA_MDATAALIGN_BYTE			0
#define DMA_MDATAALIGN_HALFWORD		1
#define DMA_MDATAALIGN_WORD			2

/*
 * @DMA_FIFO_MODE
 * FIFO mode enable DMDIS in SxFCR
 */
#define DMA_FIFO_DISABLE		0
#define DMA_FIFO_ENABLE			1

/*
 * @DMA_FIFO_THRESHOLD
 * FIFO threshold level FTH[1:0] in SxFCR
 */
#define DMA_FIFO_THRESHOLD_1_4		0
#define DMA_FIFO_THRESHOLD_1_2		1
#define DMA_FIFO_THRESHOLD_3_4		2
#define DMA_FIFO_THRESHOLD_FULL		3

/*
 * @DMA_BURST
 * Burst transfer size of the memory and the peripheral side, MBURST and PBURST in SxCR
 */
#define DMA_BURST_SINGLE		0
#define DMA_BURST_INCR4			1
#define DMA_BURST_INCR8			2
#define DMA_BURST_INCR16		3

/*
 * @DMA_TRANSFER_COMPLETE
 * Transfer complete flag positions per stream in LISR/HISR
 */
#define DMA_FLAG_TCIF0		(1U << 5)
#define DMA_FLAG_TCIF1		(1U << 11)
#define DMA_FLAG_TCIF2		(1U << 21)
#define DMA_FLAG_TCIF3		(1U << 27)
#define DMA_FLAG_TCIF4		(1U << 5)
#define DMA_FLAG_TCIF5		(1U << 11)
#define DMA_FLAG_TCIF6		(1U << 21)
#define DMA_FLAG_TCIF7		(1U << 27)

#define DMA_FLAG_HTIF0		(1U << 4)
#define DMA_FLAG_HTIF1		(1U << 10)
#define DMA_FLAG_HTIF2		(1U << 20)
#define DMA_FLAG_HTIF3		(1U << 26)
#define DMA_FLAG_HTIF4		(1U << 4)
#define DMA_FLAG_HTIF5		(1U << 10)
#define DMA_FLAG_HTIF6		(1U << 20)
#define DMA_FLAG_HTIF7		(1U << 26)

#define DMA_FLAG_TEIF0		(1U << 3)
#define DMA_FLAG_TEIF1		(1U << 9)
#define DMA_FLAG_TEIF2		(1U << 19)
#define DMA_FLAG_TEIF3		(1U << 25)
#define DMA_FLAG_TEIF4		(1U << 3)
#define DMA_FLAG_TEIF5		(1U << 9)
#define DMA_FLAG_TEIF6		(1U << 19)
#define DMA_FLAG_TEIF7		(1U << 25)

#define DMA_FLAG_DMEIF0		(1U << 2)
#define DMA_FLAG_DMEIF1		(1U << 8)
#define DMA_FLAG_DMEIF2		(1U << 18)
#define DMA_FLAG_DMEIF3		(1U << 24)
#define DMA_FLAG_DMEIF4		(1U << 2)
#define DMA_FLAG_DMEIF5		(1U << 8)
#define DMA_FLAG_DMEIF6		(1U << 18)
#define DMA_FLAG_DMEIF7		(1U << 24)

#define DMA_FLAG_FEIF0		(1U << 0)
#define DMA_FLAG_FEIF1		(1U << 6)
#define DMA_FLAG_FEIF2		(1U << 16)
#define DMA_FLAG_FEIF3		(1U << 22)
#define DMA_FLAG_FEIF4		(1U << 0)
#define DMA_FLAG_FEIF5		(1U << 6)
#define DMA_FLAG_FEIF6		(1U << 16)
#define DMA_FLAG_FEIF7		(1U << 22)

/*
 * @DMA_FLAG_ALL
 * Every flag of one stream in LISR or HISR, the mask DMA_Start, DMA_Stop and
 * DMA_DeInit write to the clear register
 */
#define DMA_FLAG_ALL		0xFFFFFFFFU

/*
 * @DMA_INTERRUPT_ENABLE
 * Interrupt enable bits in SxCR
 */
#define DMA_IT_TCIE			(1U << 4)	// Transfer complete interrupt enable
#define DMA_IT_HTIE			(1U << 3)	// Half transfer interrupt enable
#define DMA_IT_TEIE			(1U << 2)	// Transfer error interrupt enable
#define DMA_IT_DMEIE		(1U << 1)	// Direct mode error interrupt enable
#define DMA_IT_FEIE			(1U << 7)	// FIFO error interrupt enable (in SxFCR)

/*
 * @DMA_TIMEOUT
 * Poll budget of every blocking wait in this driver, counted in SxCR reads: the driver owns
 * no time base, so a wait spends a counted number of polls, not milliseconds
 */

#define DMA_STREAM_DISABLE_TIMEOUT_LOOPS		100000U

/*
 * Configuration structure for a DMA stream
 */
typedef struct
{
	uint32_t	DMA_Channel;						// Possible values from @DMA_CHANNEL_SELECT
	uint32_t	DMA_PeripheralDataSize;				// Possible values from @DMA_PERIPHERAL_DATA_SIZE
	uint32_t	DMA_MemoryDataSize;					// Possible values from @DMA_MEMORY_DATA_SIZE
	uint32_t	DMA_PeripheralInc;					// Possible values from @DMA_PERIPHERAL_INC
	uint32_t	DMA_MemoryInc;						// Possible values from @DMA_MEMORY_INC
	uint32_t	DMA_Mode;							// Possible values from @DMA_CIRCULAR_MODE
	uint32_t	DMA_Priority;						// Possible values from @DMA_PRIORITY
	uint32_t	DMA_FIFOMode;						// Possible values from @DMA_FIFO_MODE
	uint32_t	DMA_FIFOThreshold;					// Possible values from @DMA_FIFO_THRESHOLD
	uint32_t	DMA_DIR;							// Possible values from @DMA_DATA_DIRECTION
	uint32_t	DMA_PeripheralBurst;				// Possible values from @DMA_BURST
	uint32_t	DMA_MemoryBurst;					// Possible values from @DMA_BURST
} DMA_InitConfig_t;

/*
 * @DMA_EVENTS
 * Events reported to a per-handle DMA callback and to the weak fallback callbacks.
 */
#define DMA_EVENT_HALF_COMPLETE		0
#define DMA_EVENT_COMPLETE			1
#define DMA_EVENT_ERROR				2

typedef struct DMA_Handle_t DMA_Handle_t;

/*
 * @DMA_CALLBACK_T
 * Per-handle event callback. Runs in ISR context; the user context is passed
 * first. The callback must be short and ISR-safe and must defer task work.
 */
typedef void (*DMA_Callback_t)(void *pUserContext, DMA_Handle_t *pDMAHandle, uint8_t Event);

/*
 * Handle structure for a DMA stream
 */
struct DMA_Handle_t
{
	DMA_StreamRegDef_t	*pStream; // Stream base address (S0-S7 of DMA1/DMA2)
	DMA_RegDef_t *pDMAx; // DMA1 or DMA2 base address
	DMA_InitConfig_t	DMA_InitConfig;
	uint32_t StreamNumber; // Stream number 0-7
	DMA_Callback_t callback; // Optional per-handle event callback
	void *user_context; // Opaque context passed to callback
};

/******************************************************************************************
 * APIs supported by this driver
******************************************************************************************/

/* Peripheral Clock setup */

/*********************************************************************
 * @fn                DMA_PeriClockControl
 *
 * @brief             Enables or disables the AHB1 clock of DMAx through the shared clock
 *                    helper, so DMA1 and DMA2 need no separate code path. One register write,
 *                    no polling. A thin wrapper over PeriClockControl through
 *                    PERIPH_CLOCK_CONTROL, so the clock table stays private to this driver.
 *
 * @param[in]         pDMAx: DMA1 or DMA2, NULL is rejected by PeriClockControl
 * @param[in]         EnorDi: ENABLE turns the clock on, DISABLE turns it off
 *
 * @return            STATUS_OK, STATUS_INVALID_PARAM when pDMAx is not DMA1/DMA2 or EnorDi is invalid
 */
Status_t DMA_PeriClockControl(DMA_RegDef_t *pDMAx, uint8_t EnorDi);

/* Init and De-init */

/* Interrupt handling */

/*********************************************************************
 * @fn                DMA_Init
 *
 * @brief             Validates the handle, enables the DMAx clock and hands the configuration
 *                    to DMA_Config. The handle must already carry pDMAx, pStream, StreamNumber
 *                    and DMA_InitConfig. Blocking for the register writes only.
 *
 * @param[in]         pDMAHandle: pointer to DMA_Handle_t with the stream and its settings
 *
 * @return            STATUS_OK, STATUS_INVALID_PARAM when a handle field is invalid
 */
Status_t DMA_Init(DMA_Handle_t *pDMAHandle);

/*********************************************************************
 * @fn                DMA_DeInit
 *
 * @brief             Returns one stream to its reset state: hands the disable-and-wait sequence to
 *                    DMA_Stop, which also clears the stream flags, then zeroes CR, NDTR, PAR,
 *                    M0AR, M1AR and FCR.
 *
 * @param[in]         pDMAHandle: pointer to DMA_Handle_t naming the stream to reset
 *
 * @return            STATUS_OK, STATUS_INVALID_PARAM on invalid handle, STATUS_BUSY when
 *                    the stream cannot be stopped immediately, or STATUS_TIMEOUT
 */
Status_t DMA_DeInit(DMA_Handle_t *pDMAHandle);

/* Configuration */

/*********************************************************************
 * @fn                DMA_Config
 *
 * @brief             Clears CR and FCR, then writes every field of SxCR from DMA_InitConfig
 *                    (channel, bursts, priority, increments, sizes, direction, mode) and the four
 *                    interrupt enables (TC, HT, TE, DME), then FTH and DMDIS of SxFCR, and arms
 *                    FEIE when the FIFO is enabled, one ModifyField, PeriEnable or InsertBits
 *                    call per field. Refuses to program a stream that is still enabled.
 *
 * @Note              Memory-to-memory needs the FIFO enabled and circular mode off (RM0090), so a
 *                    configuration that asks for either is refused.
 *
 * @param[in]         pDMAHandle: pointer to DMA_Handle_t with the stream and its settings
 *
 * @return            STATUS_OK, STATUS_INVALID_PARAM on invalid handle/config,
 *                    STATUS_NOT_SUPPORTED for an unsupported memory-to-memory combination,
 *                    or STATUS_BUSY when the stream is still enabled
 */
Status_t DMA_Config(DMA_Handle_t *pDMAHandle);

/* Transfer control */

/*********************************************************************
 * @fn                DMA_Start
 *
 * @brief             Programs PAR, M0AR and NDTR, clears the pending flags of the stream and
 *                    then sets EN to start the transfer. The stream must be disabled, so a
 *                    transfer in flight has to be stopped with DMA_Stop first.
 *
 * @param[in]         pDMAHandle: pointer to DMA_Handle_t naming the stream
 * @param[in]         SrcAddress: logical source address for the configured direction
 * @param[in]         DstAddress: logical destination address for the configured direction
 * @param[in]         DataLength: number of data items, 1 to 0xFFFF, stored in NDTR
 *
 * @return            STATUS_OK, STATUS_INVALID_PARAM on invalid handle/length,
 *                    STATUS_NOT_SUPPORTED on an invalid direction, STATUS_BUSY when enabled
 */
Status_t DMA_Start(DMA_Handle_t *pDMAHandle, uint32_t SrcAddress, uint32_t DstAddress, uint32_t DataLength);

/*********************************************************************
 * @fn                DMA_Stop
 *
 * @brief             Clears EN and waits for the hardware to acknowledge through WaitForFlagReset,
 *                    bounded by DMA_STREAM_DISABLE_TIMEOUT_LOOPS so a stuck stream cannot hang the
 *                    caller, then clears the stream flags.
 *
 * @param[in]         pDMAHandle: pointer to DMA_Handle_t naming the stream to stop
 *
 * @return            STATUS_OK, STATUS_INVALID_PARAM on invalid handle, STATUS_TIMEOUT when
 *                    the stream never reports disabled
 */
Status_t DMA_Stop(DMA_Handle_t *pDMAHandle);

/*********************************************************************
 * @fn                DMA_PeripheralTransfer
 *
 * @brief             One-shot DMA transfer setup between memory and a peripheral
 *                    (USART/SPI/I2C data register). Forwards to DMA_Start with the peripheral
 *                    address as PAR, so the setup checks exist once and both entry points
 *                    cannot drift apart. Kept because a peripheral request reads better than a
 *                    generic source and destination pair at the call site.
 *
 * @param[in]         pDMAHandle: handle of the DMA stream to use
 * @param[in]         PeriphAddr: peripheral data register address (PAR)
 * @param[in]         MemAddr: memory buffer address (M0AR)
 * @param[in]         Length: number of data items to transfer
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid handle/length,
 *                    STATUS_NOT_SUPPORTED for memory-to-memory, STATUS_BUSY when enabled.
 */
Status_t DMA_PeripheralTransfer(DMA_Handle_t *pDMAHandle, uint32_t PeriphAddr, uint32_t MemAddr, uint32_t Length);

/* Status / flag helpers */

/*********************************************************************
 * @fn                DMA_IRQHandling
 *
 * @brief             Reads LISR or HISR for the stream once, then on a half-transfer,
 *                    transfer-complete, transfer-error, direct-mode error or FIFO error flag
 *                    clears that flag through DMA_ClearFlag and calls the matching weak callback;
 *                    the three error flags all report through DMA_TransferErrorCallback.
 *                    Intended to be called from the stream IRQ handler.
 *
 * @param[in]         pDMAHandle: pointer to DMA_Handle_t naming the stream
 *
 * @return            None
 *
 * @Note              DMA_Config arms TC, HT, TE and DME, plus FEIE when the FIFO is enabled.
 *                    Every armed flag has a branch here, so no unserviced error can hold the IRQ
 *                    line.
 */
void DMA_IRQHandling(DMA_Handle_t *pDMAHandle);

/* Weak callback - application overrides this */

/*********************************************************************
 * @fn                DMA_TransferCompleteCallback
 *
 * @brief             Weak hook called from DMA_IRQHandling after a transfer-complete flag has
 *                    been cleared. The default body does nothing, the application overrides it
 *                    to move the next buffer or signal a task. Runs in interrupt context.
 *
 * @param[in]         pDMAHandle: pointer to the handle whose transfer finished
 *
 * @return            None
 */
__weak void DMA_TransferCompleteCallback(DMA_Handle_t *pDMAHandle);

/*********************************************************************
 * @fn                DMA_TransferHalfCompleteCallback
 *
 * @brief             Weak hook called from DMA_IRQHandling after a half-transfer flag has
 *                    been cleared. The default body does nothing, the application overrides it
 *                    to prepare the second half of a ping-pong buffer. Runs in interrupt context.
 *
 * @param[in]         pDMAHandle: pointer to the handle whose transfer reached halfway
 *
 * @return            None
 */
__weak void DMA_TransferHalfCompleteCallback(DMA_Handle_t *pDMAHandle);

/*********************************************************************
 * @fn                DMA_TransferErrorCallback
 *
 * @brief             Weak hook called from DMA_IRQHandling after a transfer, direct-mode or FIFO
 *                    error flag has been cleared. The default body does nothing, the application
 *                    overrides it to abort or retry the transfer. Runs in interrupt context.
 *
 * @param[in]         pDMAHandle: pointer to the handle whose transfer failed
 *
 * @return            None
 */
__weak void DMA_TransferErrorCallback(DMA_Handle_t *pDMAHandle);

/*********************************************************************
 * @fn                DMA_RegisterCallback
 *
 * @brief             Registers a per-handle event callback with its user context.
 *                    Pass NULL to fall back to the weak callbacks. The callback
 *                    runs in ISR context and must be short and ISR-safe.
 *
 * @param[in]         pDMAHandle: pointer to a valid initialized DMA handle
 * @param[in]         pCallback: callback, or NULL to use the weak callbacks
 * @param[in]         pUserContext: context passed first to pCallback
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid handle
 */
Status_t DMA_RegisterCallback(DMA_Handle_t *pDMAHandle, DMA_Callback_t pCallback,
	void *pUserContext);

/*********************************************************************
 * @fn                DMA_GetFlagStatus
 *
 * @brief             Reads one flag of one stream from LISR or HISR through the shared
 *                    GetFlagStatus primitive. Streams 0-3 report in LISR, 4-7 in HISR. Read
 *                    only, it does not clear the flag.
 *
 * @param[in]         pDMAx: DMA1 or DMA2, NULL returns FLAG_RESET
 * @param[in]         StreamNumber: stream 0 to 7, a larger value returns FLAG_RESET
 * @param[in]         Flag: DMA_FLAG_* mask to test
 *
 * @return            FLAG_SET when the flag is up, FLAG_RESET otherwise
 */
uint8_t DMA_GetFlagStatus(DMA_RegDef_t *pDMAx, uint8_t StreamNumber, uint32_t Flag);

/*********************************************************************
 * @fn                DMA_ClearFlag
 *
 * @brief             Clears the given mask in LIFCR or HIFCR, which drops every flag selected
 *                    in it. The mask goes through InsertBits because both registers are rc_w1:
 *                    a bit written as 1 clears its flag and a bit written as 0 keeps it, so
 *                    ClearFlag (which writes 0 to clear) would leave every flag standing.
 *
 * @param[in]         pDMAx: DMA1 or DMA2, NULL is rejected
 * @param[in]         StreamNumber: stream 0 to 7, selects LIFCR or HIFCR
 * @param[in]         Flag: DMA_FLAG_* mask to clear, DMA_FLAG_ALL for the whole stream
 *
 * @return            STATUS_OK, STATUS_INVALID_PARAM on invalid instance, stream, or flag mask
 */
Status_t DMA_ClearFlag(DMA_RegDef_t *pDMAx, uint8_t StreamNumber, uint32_t Flag);

#endif /* INC_STM32F446XX_DMA_DRIVER_H_ */
