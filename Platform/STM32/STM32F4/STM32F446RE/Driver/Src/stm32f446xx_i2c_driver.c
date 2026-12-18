/**
 * @file    stm32f446xx_i2c_driver.c
 * @brief   STM32F446RE I2C driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_i2c_driver.h"

static void i2c_generate_start(I2C_RegDef_t *pI2Cx);
static void i2c_send_address_write(I2C_RegDef_t *pI2Cx, uint8_t SlaveAddr);
static void i2c_send_address_read(I2C_RegDef_t *pI2Cx, uint8_t SlaveAddr);
static Status_t i2c_master_addr_phase(I2C_Handle_t *pI2CHandle, uint8_t SlaveAddr, uint8_t Read);
static Status_t i2c_send_bytes(I2C_Handle_t *pI2CHandle, uint8_t *pBuffer, uint32_t Len, uint8_t Sr);
static Status_t i2c_receive_bytes(I2C_Handle_t *pI2CHandle, uint8_t *pBuffer, uint32_t Len, uint8_t Sr);
static void i2c_clear_addr_flag(I2C_Handle_t *pI2CHandle);
static void i2c_handle_txe_interrupt(I2C_Handle_t *pI2CHandle);
static void i2c_handle_rxne_interrupt(I2C_Handle_t *pI2CHandle);
static void i2c_close_transfer(I2C_Handle_t *pI2CHandle);
static uint8_t i2c_it_start_valid(const I2C_Handle_t *pI2CHandle, const uint8_t *pBuffer,
	uint32_t Len, uint8_t SlaveAddr);
static void i2c_interrupts_control(I2C_RegDef_t *pI2Cx, uint8_t EnorDi);

/* One entry per instance: I2C1, I2C2 and I2C3 all hang on APB1 */

static const PeriClock_t I2C_ClockTable[] =
{
	{ I2C1, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_I2C1EN, RCC_APB1RSTR_I2C1RST },
	{ I2C2, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_I2C2EN, RCC_APB1RSTR_I2C2RST },
	{ I2C3, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_I2C3EN, RCC_APB1RSTR_I2C3RST },
};

Status_t I2C_PeriClockControl(I2C_RegDef_t *pI2Cx, uint8_t EnorDi)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (pI2Cx == NULL)
	{
		return STATUS_ERROR;
	}

	return PERIPH_CLOCK_CONTROL(I2C_ClockTable, pI2Cx, EnorDi);
}

Status_t I2C_Init(I2C_Handle_t *pI2CHandle)
{
	// Nothing is configured on an invalid request: the CCR divisor below divides by
	// I2C_SCLSpeed, so a speed of 0 would divide by zero instead of configuring the bus, the
	// own address has to fit the 7-bit field of OAR1, and ACK and DUTY are single-bit fields
	// an out-of-range value would silently turn into the wrong setting through the masks below
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL) ||
			(pI2CHandle->I2C_Config.I2C_SCLSpeed == 0) ||
			(pI2CHandle->I2C_Config.I2C_DeviceAddress > 0x7F) ||
			(pI2CHandle->I2C_Config.I2C_AckControl > I2C_ACK_ENABLE) ||
			(pI2CHandle->I2C_Config.I2C_FMDutyCycle > I2C_FM_DUTY_16_9))
	{
		return STATUS_ERROR;
	}

	uint32_t tempreg = 0;
	uint32_t pclk1;
	uint16_t ccr_value = 0;
	pclk1 = RCC_GetPCLK1Value();

	// The divisor is computed before the first register write: a value the 12-bit CCR field
	// cannot hold would be truncated into a different SCL speed, and a divisor of 0 means the
	// target speed is above what the bus clock can produce, so neither reaches the registers
	if (pI2CHandle->I2C_Config.I2C_SCLSpeed <= I2C_SCL_SPEED_SM)
	{
		ccr_value = (uint16_t)(pclk1 / (2 * pI2CHandle->I2C_Config.I2C_SCLSpeed));
	}
	else if (pI2CHandle->I2C_Config.I2C_FMDutyCycle == I2C_FM_DUTY_2)
	{
		ccr_value = (uint16_t)(pclk1 / (3 * pI2CHandle->I2C_Config.I2C_SCLSpeed));
	}
	else
	{
		ccr_value = (uint16_t)(pclk1 / (25 * pI2CHandle->I2C_Config.I2C_SCLSpeed));
	}

	if ((ccr_value == 0) || (ccr_value > 0x0FFF))
	{
		return STATUS_ERROR;
	}

	//1. The clock has to run before any register of the peripheral is written
	if (I2C_PeriClockControl(pI2CHandle->pI2Cx, ENABLE) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//2. ACK decides whether this peripheral answers its own address and the bytes it receives
	tempreg = (uint32_t)(pI2CHandle->I2C_Config.I2C_AckControl & 0x01U) << I2C_CR1_ACK;
	pI2CHandle->pI2Cx->CR1 = tempreg;

	//3. CR2: FREQ is the APB1 clock in MHz.
	tempreg = 0;
	tempreg |= ((pclk1 / 1000000) & 0x3F);
	pI2CHandle->pI2Cx->CR2 = tempreg;

	//4. The own address sits in bits 7:1; the reserved bit of OAR1 has to stay set, and ADDMODE
	// stays clear for 7-bit addressing
	tempreg = (uint32_t)pI2CHandle->I2C_Config.I2C_DeviceAddress << I2C_OAR1_ADD71;
	tempreg |= (1U << I2C_OAR1_RESERVED14);
	pI2CHandle->pI2Cx->OAR1 = tempreg;

	//5. CCR holds the clock divisor: standard mode divides the APB1 clock by twice the target,
	// fast mode by three times or twenty-five times depending on the duty cycle; the value was
	// computed and range-checked above
	tempreg = 0;
	if (pI2CHandle->I2C_Config.I2C_SCLSpeed <= I2C_SCL_SPEED_SM)
	{
		tempreg |= ccr_value;
	}
	else
	{
		// F/S selects fast mode and DUTY the t_low/t_high ratio of that mode
		tempreg |= (1U << I2C_CCR_FS);
		tempreg |= (uint32_t)(pI2CHandle->I2C_Config.I2C_FMDutyCycle & 0x01U) << I2C_CCR_DUTY;
		tempreg |= ccr_value;
	}

	pI2CHandle->pI2Cx->CCR = tempreg;

	//6. TRISE is the maximum rise time of SCL in peripheral clocks, plus one
	if (pI2CHandle->I2C_Config.I2C_SCLSpeed <= I2C_SCL_SPEED_SM)
	{
		tempreg = (pclk1 / 1000000) + 1;
	}
	else
	{
		// Fast mode allows 300 ns of rise time, so the clock is scaled to nanoseconds first.
		// The clock is divided by 1000 before the multiplication: PCLK1 * 300 overflows
		// 32 bits above 14.3 MHz and APB1 may run at 45 MHz
		tempreg = (((pclk1 / 1000) * 300) / 1000000) + 1;
	}

	pI2CHandle->pI2Cx->TRISE = (tempreg & 0x3F);

	return STATUS_OK;
}

Status_t I2C_SlaveInit(I2C_Handle_t *pI2CHandle)
{
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL))
	{
		return STATUS_ERROR;
	}

	uint8_t addr = pI2CHandle->I2C_Config.I2C_DeviceAddress;
	Status_t ret;

	// In 7-bit mode the own address sits in OAR1 bits 7:1; bit 0 is reserved.
	if (addr > 0x7F)
	{
		return STATUS_ERROR;
	}

	//1. PE has to be 0 for OAR1 and CR1 to accept the writes, so a second I2C_SlaveInit on a
	// running peripheral cannot silently keep the old address and ACK setting
	ret = PeriEnable(&pI2CHandle->pI2Cx->CR1, I2C_CR1_PE, DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//2. OAR1 keeps ADDMODE and its reserved bit 14: only the own-address field is rewritten,
	// so I2C_AddressingMode is not undone here
	ret = ModifyField(&pI2CHandle->pI2Cx->OAR1, I2C_OAR1_ADD71, 7U, addr);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//3. bit 14 has to read as 1 for the peripheral to accept the address
	ret = PeriEnable(&pI2CHandle->pI2Cx->OAR1, I2C_OAR1_RESERVED14, ENABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// ACK on: the slave answers its own address and every received byte.
	(void)I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_ENABLE);

	// Arm event, buffer and error interrupts so the slave EV/ER ISRs fire.
	i2c_interrupts_control(pI2CHandle->pI2Cx, ENABLE);

	// Enable the peripheral last: address matching starts now.
	(void)PeriEnable(&pI2CHandle->pI2Cx->CR1, I2C_CR1_PE, ENABLE);

	return STATUS_OK;
}

Status_t I2C_DeInit(I2C_RegDef_t *pI2Cx)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (pI2Cx == NULL)
	{
		return STATUS_ERROR;
	}

	// the reset leaves every register of the instance at its reset value; the clock enable is
	// left as the application set it, see I2C_PeriClockControl
	return PERIPH_RESET(I2C_ClockTable, pI2Cx);
}

Status_t I2C_PeripheralControl(I2C_RegDef_t *pI2Cx, uint8_t EnOrDi)
{
	if (pI2Cx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pI2Cx->CR1, I2C_CR1_PE, EnOrDi);
	return STATUS_OK;
}

Status_t I2C_ManageAcking(I2C_RegDef_t *pI2Cx, uint8_t EnorDi)
{
	// a NULL port would fault on the read-modify-write of CR1
	if (pI2Cx == NULL)
	{
		return STATUS_ERROR;
	}

	// PeriEnable does the type check on pReg and the real read-modify-write job
	return PeriEnable(&pI2Cx->CR1, I2C_CR1_ACK, EnorDi);
}

Status_t I2C_NoiseFilterConfig(I2C_RegDef_t *pI2Cx, uint8_t DNF, uint8_t AnOff)
{
	// a NULL port would fault on the write to FLTR, and DNF is a 4-bit field the mask below
	// would otherwise truncate into a different filter setting
	if ((pI2Cx == NULL) || (DNF > 0x0F))
	{
		return STATUS_ERROR;
	}

	// FLTR is write-only, so the word is rebuilt: DNF in bits 3:0, ANOFF in bit 4
	pI2Cx->FLTR = (uint32_t)(DNF | ((AnOff ? 1U : 0U) << I2C_FLTR_ANOFF));

	return STATUS_OK;
}

Status_t I2C_AddressingMode(I2C_RegDef_t *pI2Cx, uint8_t Mode)
{
	if ((pI2Cx == NULL) || (Mode > I2C_ADDRESSING_10BIT))
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pI2Cx->OAR1, I2C_OAR1_ADDMODE, Mode);

	return STATUS_OK;
}

Status_t I2C_DMAEnable(I2C_RegDef_t *pI2Cx, uint8_t EnorDi)
{
	if (pI2Cx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pI2Cx->CR2, I2C_CR2_DMAEN, EnorDi);

	return STATUS_OK;
}

Status_t I2C_MasterSendData(I2C_Handle_t *pI2CHandle, uint8_t *pTxBuffer, uint32_t Len,
						uint8_t SlaveAddr, uint8_t Sr)
{
	// A NULL handle or port would fault on the first access to pI2Cx, so nothing is started
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL))
	{
		return STATUS_ERROR;
	}

	// Nothing to send means no START either: an empty address phase would leave the bus taken
	// with no transfer to follow. SlaveAddr has to fit the 7-bit address field, bit 0 of the
	// address byte on the wire is the R/W bit and belongs to the driver
	if ((Len == 0U) || (pTxBuffer == NULL) || (SlaveAddr > 0x7F))
	{
		return STATUS_ERROR;
	}

	//1. START, the slave address for a write, and the ADDR handshake
	if (i2c_master_addr_phase(pI2CHandle, SlaveAddr, 0U) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	i2c_clear_addr_flag(pI2CHandle);

	//2. one byte per TXE, then release the bus unless the caller wants a repeated start
	return i2c_send_bytes(pI2CHandle, pTxBuffer, Len, Sr);
}

Status_t I2C_MasterReceiveData(I2C_Handle_t *pI2CHandle, uint8_t *pRxBuffer, uint32_t Len,
						 uint8_t SlaveAddr, uint8_t Sr)
{
	// A NULL handle or port would fault on the first access to pI2Cx, so nothing is started
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL))
	{
		return STATUS_ERROR;
	}

	if ((Len == 0U) || (pRxBuffer == NULL) || (SlaveAddr > 0x7F))
	{
		return STATUS_ERROR;
	}

	//1. START, the slave address for a read, and the ADDR handshake
	if (i2c_master_addr_phase(pI2CHandle, SlaveAddr, 1U) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//2. the byte phase, including the NACK/STOP of the last byte and the ACK restore
	return i2c_receive_bytes(pI2CHandle, pRxBuffer, Len, Sr);
}

Status_t I2C_MemWrite(I2C_Handle_t *pI2CHandle, uint8_t SlaveAddr,
						uint16_t MemAddress, uint8_t MemAddrSize,
						uint8_t *pData, uint32_t DataLen)
{
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL) ||
		(pData == NULL) || (DataLen == 0U) || (SlaveAddr > 0x7F) ||
		((MemAddrSize != 1U) && (MemAddrSize != 2U)))
	{
		return STATUS_ERROR;
	}

	if (i2c_master_addr_phase(pI2CHandle, SlaveAddr, 0U) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	i2c_clear_addr_flag(pI2CHandle);

	// the memory address goes out MSB first, one byte at a time
	if (MemAddrSize == 2U)
	{
		if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}

		pI2CHandle->pI2Cx->DR = (uint8_t)(MemAddress >> 8);
	}

	if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS) != STATUS_OK)
	{
		return STATUS_TIMEOUT;
	}

	pI2CHandle->pI2Cx->DR = (uint8_t)(MemAddress & 0xFF);

	// the data bytes and the STOP are the same tail as a plain master transmit
	return i2c_send_bytes(pI2CHandle, pData, DataLen, I2C_DISABLE_SR);
}

Status_t I2C_MemRead(I2C_Handle_t *pI2CHandle, uint8_t SlaveAddr,
						uint16_t MemAddress, uint8_t MemAddrSize,
						uint8_t *pData, uint32_t DataLen)
{
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL) ||
		(pData == NULL) || (DataLen == 0U) || (SlaveAddr > 0x7F) ||
		((MemAddrSize != 1U) && (MemAddrSize != 2U)))
	{
		return STATUS_ERROR;
	}

	if (i2c_master_addr_phase(pI2CHandle, SlaveAddr, 0U) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	i2c_clear_addr_flag(pI2CHandle);

	// the memory address goes out MSB first, one byte at a time
	if (MemAddrSize == 2U)
	{
		if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}

		pI2CHandle->pI2Cx->DR = (uint8_t)(MemAddress >> 8);
	}

	if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS) != STATUS_OK)
	{
		return STATUS_TIMEOUT;
	}

	pI2CHandle->pI2Cx->DR = (uint8_t)(MemAddress & 0xFF);

	// BTF says the address byte left the peripheral; only then may the repeated START follow
	if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_BTF, I2C_TIMEOUT_LOOPS) != STATUS_OK)
	{
		return STATUS_TIMEOUT;
	}

	// repeated START, this time with the read half of the address
	if (i2c_master_addr_phase(pI2CHandle, SlaveAddr, 1U) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return i2c_receive_bytes(pI2CHandle, pData, DataLen, I2C_DISABLE_SR);
}

Status_t I2C_GenerateStopCondition(I2C_RegDef_t *pI2Cx)
{
	// the port is validated before CR1 is addressed, so a NULL port cannot form an address at 0
	if (pI2Cx == NULL)
	{
		return STATUS_ERROR;
	}

	// STOP is a single bit, so PeriEnable does the read-modify-write
	return PeriEnable(&pI2Cx->CR1, I2C_CR1_STOP, ENABLE);
}

uint8_t I2C_MasterSendDataIT(I2C_Handle_t *pI2CHandle, uint8_t *pTxBuffer, uint32_t Len,
							 uint8_t SlaveAddr, uint8_t Sr)
{
	// a NULL handle or port is refused the way a busy one is, before anything is dereferenced
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL))
	{
		return I2C_BUSY_IN_TX;
	}

	uint8_t busystate = pI2CHandle->TxRxState;
	uint8_t start_valid;

	// a start is refused on an empty request, a bad address or a handle that is already busy
	start_valid = i2c_it_start_valid(pI2CHandle, pTxBuffer, Len, SlaveAddr);

	if (start_valid)
	{
		//1. The ISR walks the transfer from these fields
		pI2CHandle->pTxBuffer = pTxBuffer;
		pI2CHandle->TxLen = Len;
		pI2CHandle->DevAddr = SlaveAddr;
		pI2CHandle->Sr = Sr;
		pI2CHandle->TxRxState = I2C_BUSY_IN_TX;

		//2. Take the bus; the SB interrupt runs the address phase
		i2c_generate_start(pI2CHandle->pI2Cx);

		//3. Arm the event, buffer and error interrupts of this transfer
		i2c_interrupts_control(pI2CHandle->pI2Cx, ENABLE);
	}

	return busystate;
}

uint8_t I2C_MasterReceiveDataIT(I2C_Handle_t *pI2CHandle, uint8_t *pRxBuffer, uint32_t Len,
								uint8_t SlaveAddr, uint8_t Sr)
{
	// a NULL handle or port is refused the way a busy one is, before anything is dereferenced
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL))
	{
		return I2C_BUSY_IN_RX;
	}

	uint8_t busystate = pI2CHandle->TxRxState;
	uint8_t start_valid;

	// the same refusal set as I2C_MasterSendDataIT
	start_valid = i2c_it_start_valid(pI2CHandle, pRxBuffer, Len, SlaveAddr);

	if (start_valid)
	{
		pI2CHandle->pRxBuffer = pRxBuffer;
		pI2CHandle->RxLen = Len;

		// The requested length is kept apart from the counter because the last byte is NACKed,
		// which needs to be known before the counter reaches it
		pI2CHandle->RxSize = Len;
		pI2CHandle->DevAddr = SlaveAddr;
		pI2CHandle->Sr = Sr;
		pI2CHandle->TxRxState = I2C_BUSY_IN_RX;

		i2c_generate_start(pI2CHandle->pI2Cx);

		i2c_interrupts_control(pI2CHandle->pI2Cx, ENABLE);
	}

	return busystate;
}

void I2C_CloseSendData(I2C_Handle_t *pI2CHandle)
{
	// a NULL handle or port would fault on the first write to CR2, so the close is ignored
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL))
	{
		return;
	}

	i2c_close_transfer(pI2CHandle);
	pI2CHandle->pTxBuffer = NULL;
	pI2CHandle->TxLen = 0;
}

void I2C_CloseReceiveData(I2C_Handle_t *pI2CHandle)
{
	// a NULL handle or port would fault on the first write to CR2, so the close is ignored
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL))
	{
		return;
	}

	i2c_close_transfer(pI2CHandle);
	pI2CHandle->pRxBuffer = NULL;
	pI2CHandle->RxLen = 0;
	pI2CHandle->RxSize = 0;

	// The last byte of a multi-byte reception was NACKed, so ACK is put back for the next one
	if (pI2CHandle->I2C_Config.I2C_AckControl == I2C_ACK_ENABLE)
	{
		(void)I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_ENABLE);
	}
}

Status_t I2C_SlaveSendData(I2C_RegDef_t *pI2C, uint8_t data)
{
	// a NULL port would fault on the write to DR
	if (pI2C == NULL)
	{
		return STATUS_ERROR;
	}

	pI2C->DR = data;

	return STATUS_OK;
}

uint8_t I2C_SlaveReceiveData(I2C_RegDef_t *pI2C)
{
	// a NULL port would fault on the read of DR, so no byte is reported
	if (pI2C == NULL)
	{
		return I2C_DATA_INVALID;
	}

	return (uint8_t)pI2C->DR;
}

Status_t I2C_SlaveEnableDisableCallbackEvents(I2C_RegDef_t *pI2Cx, uint8_t EnorDi)
{
	// a NULL port would fault on the read-modify-write of CR2
	if (pI2Cx == NULL)
	{
		return STATUS_ERROR;
	}

	// The three enables move together: ITEVTEN alone would leave the data phase of a slave
	// transfer unreported, so the caller cannot arm them one at a time
	i2c_interrupts_control(pI2Cx, EnorDi);

	return STATUS_OK;
}

Status_t I2C_ClearFlag(I2C_RegDef_t *pI2Cx, uint32_t Flag)
{
	if (pI2Cx == NULL)
	{
		return STATUS_ERROR;
	}

	// SB, ADDR, BTF, STOPF, RXNE and TXE clear on specific register accesses; writing 0 to them
	// has no effect, so they are masked out and ClearFlag does the read-modify-write on the flags
	// that really are rc_w0 (BERR, ARLO, AF, OVR, TIMEOUT)
	return ClearFlag(&pI2Cx->SR1, Flag & ~(I2C_FLAG_SB | I2C_FLAG_ADDR |
		I2C_FLAG_BTF | I2C_FLAG_STOPF | I2C_FLAG_RXNE | I2C_FLAG_TXE));
}

void I2C_EV_IRQHandling(I2C_Handle_t *pI2CHandle)
{
	// a NULL handle or port would fault on the first read of CR2, so the interrupt is ignored
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL))
	{
		return;
	}

	// This handler serves master and slave mode, so every event is checked against the mode the
	// peripheral is actually in
	uint32_t temp1 = pI2CHandle->pI2Cx->CR2 & (1U << I2C_CR2_ITEVTEN);
	uint32_t temp2 = pI2CHandle->pI2Cx->CR2 & (1U << I2C_CR2_ITBUFEN);
	uint32_t temp3;

	temp3 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_SB);

	//1. SB: the START is on the wire, so the address phase runs next. SB is master only, a slave
	// never sets it
	if (temp1 && temp3)
	{
		if (pI2CHandle->TxRxState == I2C_BUSY_IN_TX)
		{
			i2c_send_address_write(pI2CHandle->pI2Cx, pI2CHandle->DevAddr);
		}
		else if (pI2CHandle->TxRxState == I2C_BUSY_IN_RX)
		{
			i2c_send_address_read(pI2CHandle->pI2Cx, pI2CHandle->DevAddr);
		}
	}

	temp3 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_ADDR);

	//2. ADDR: the address was sent in master mode, or matched in slave mode
	if (temp1 && temp3)
	{
		i2c_clear_addr_flag(pI2CHandle);
	}

	temp3 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_BTF);

	//3. BTF: a byte finished in both directions. A transmit ends here rather than on TXE,
	// because only BTF says the last byte really left the peripheral
	if (temp1 && temp3)
	{
		if (pI2CHandle->TxRxState == I2C_BUSY_IN_TX)
		{
			if (pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_TXE))
			{
				if (pI2CHandle->TxLen == 0)
				{
					// Both TXE and BTF are set with nothing left to send, so the transfer is over
					if (pI2CHandle->Sr == I2C_DISABLE_SR)
					{
						(void)I2C_GenerateStopCondition(pI2CHandle->pI2Cx);
					}

					I2C_CloseSendData(pI2CHandle);
					I2C_ApplicationEventCallback(pI2CHandle, I2C_EV_TX_CMPLT);
				}
			}
		}
	}

	temp3 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_STOPF);

	//4. STOPF: a master put a STOP on the bus. Slave mode only, a master never sets it. The flag
	// is cleared by reading SR1 and then writing CR1, which is why CR1 is written back
	if (temp1 && temp3)
	{
		(void)pI2CHandle->pI2Cx->SR1;
		pI2CHandle->pI2Cx->CR1 = pI2CHandle->pI2Cx->CR1;

		I2C_ApplicationEventCallback(pI2CHandle, I2C_EV_STOP);
	}

	temp3 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_TXE);

	//5. TXE: DR is empty. ITBUFEN gates it, because a transmit also needs TXE at the very end,
	// when the last byte has already been handed over and nothing is left to load
	if (temp1 && temp2 && temp3)
	{
		if (pI2CHandle->pI2Cx->SR2 & (1U << I2C_SR2_MSL))
		{
			if (pI2CHandle->TxRxState == I2C_BUSY_IN_TX)
			{
				i2c_handle_txe_interrupt(pI2CHandle);
			}
		}
		else
		{
			// Slave mode: TRA says this peripheral is the one transmitting, so the application
			// is asked for the next byte instead of the driver touching DR
			if (pI2CHandle->pI2Cx->SR2 & (1U << I2C_SR2_TRA))
			{
				I2C_ApplicationEventCallback(pI2CHandle, I2C_EV_DATA_REQ);
			}
		}
	}

	temp3 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_RXNE);

	//6. RXNE: DR holds a byte that was never read
	if (temp1 && temp2 && temp3)
	{
		if (pI2CHandle->pI2Cx->SR2 & (1U << I2C_SR2_MSL))
		{
			if (pI2CHandle->TxRxState == I2C_BUSY_IN_RX)
			{
				i2c_handle_rxne_interrupt(pI2CHandle);
			}
		}
		else
		{
			if (!(pI2CHandle->pI2Cx->SR2 & (1U << I2C_SR2_TRA)))
			{
				I2C_ApplicationEventCallback(pI2CHandle, I2C_EV_DATA_RCV);
			}
		}
	}
}

void I2C_ER_IRQHandling(I2C_Handle_t *pI2CHandle)
{
	uint32_t temp1, temp2;

	// a NULL handle or port would fault on the first read of CR2, so the interrupt is ignored
	if ((pI2CHandle == NULL) || (pI2CHandle->pI2Cx == NULL))
	{
		return;
	}

	// Every error is reported only while ITERREN is set, which is what keeps a flag the
	// application cleared by hand from being reported twice
	temp2 = pI2CHandle->pI2Cx->CR2 & (1U << I2C_CR2_ITERREN);

	//1. BERR: a START or STOP condition appeared where the protocol does not allow one
	temp1 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_BERR);
	if (temp1 && temp2)
	{
		// Cleared by writing 0 to it, which is the one error flag that is not read-cleared
		(void)ClearBits(&pI2CHandle->pI2Cx->SR1, (1U << I2C_SR1_BERR));
		I2C_ApplicationEventCallback(pI2CHandle, I2C_ERROR_BERR);
	}

	//2. ARLO: another master won the bus while this one was still addressing
	temp1 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_ARLO);
	if (temp1 && temp2)
	{
		(void)ClearBits(&pI2CHandle->pI2Cx->SR1, (1U << I2C_SR1_ARLO));
		I2C_ApplicationEventCallback(pI2CHandle, I2C_ERROR_ARLO);
	}

	//3. AF: no slave acknowledged the address or a byte. This is the error a master meets in
	// normal use, when it addresses a slave that is not on the bus
	temp1 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_AF);
	if (temp1 && temp2)
	{
		(void)ClearBits(&pI2CHandle->pI2Cx->SR1, (1U << I2C_SR1_AF));

		// A master that was NACKed still owns the bus: hardware releases SDA on AF but generates
		// no STOP of its own, so without one the bus stays busy for every later transfer. A slave
		// does not drive SCL/SDA and must not generate a STOP (RM0390, error management)
		if (pI2CHandle->pI2Cx->SR2 & (1U << I2C_SR2_MSL))
		{
			(void)I2C_GenerateStopCondition(pI2CHandle->pI2Cx);
		}

		// The transfer is over as far as this master is concerned, so the handle is closed here:
		// the event interrupt never runs the rest of the byte phase after a NACK. Without this the
		// handle would stay busy and every later transfer would be refused
		if (pI2CHandle->TxRxState == I2C_BUSY_IN_TX)
		{
			I2C_CloseSendData(pI2CHandle);
		}
		else if (pI2CHandle->TxRxState == I2C_BUSY_IN_RX)
		{
			I2C_CloseReceiveData(pI2CHandle);
		}

		I2C_ApplicationEventCallback(pI2CHandle, I2C_ERROR_AF);
	}

	//4. OVR: a byte arrived while RXNE was still set, so the previous one was lost
	temp1 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_OVR);
	if (temp1 && temp2)
	{
		(void)ClearBits(&pI2CHandle->pI2Cx->SR1, (1U << I2C_SR1_OVR));
		I2C_ApplicationEventCallback(pI2CHandle, I2C_ERROR_OVR);
	}

	//5. TIMEOUT: SCL was held low for 25 ms, which means the slave is stuck
	temp1 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_TIMEOUT);
	if (temp1 && temp2)
	{
		(void)ClearBits(&pI2CHandle->pI2Cx->SR1, (1U << I2C_SR1_TIMEOUT));
		I2C_ApplicationEventCallback(pI2CHandle, I2C_ERROR_TIMEOUT);
	}
}

__weak void I2C_ApplicationEventCallback(I2C_Handle_t *pI2CHandle, uint8_t AppEv)
{
	// The weak default body: the application overrides this function to receive the events. Both
	// parameters are unused here, so they are discarded to keep -Wunused-parameter clean
	(void)pI2CHandle;
	(void)AppEv;
}

uint8_t I2C_IsBusBusy(I2C_RegDef_t *pI2Cx)
{
	// a NULL port would fault on the read of SR2, so no bus state is reported
	if (pI2Cx == NULL)
	{
		return (uint8_t)FLAG_RESET;
	}

	// BUSY lives in SR2, so GetFlagStatus cannot reach it by reading SR1 alone: hardware sets it
	// on START and clears it on STOP, and a slave that holds SDA low keeps it set as well
	if (pI2Cx->SR2 & (1U << I2C_SR2_BUSY))
	{
		return (uint8_t)FLAG_SET;
	}

	return (uint8_t)FLAG_RESET;
}

/* @brief Sets the START bit of CR1, which makes the master take the bus. */
static void i2c_generate_start(I2C_RegDef_t *pI2Cx)
{
	pI2Cx->CR1 |= (1U << I2C_CR1_START);
}

/* @brief Sends the slave address with the R/W bit cleared, i.e. the write half of the address. */
static void i2c_send_address_write(I2C_RegDef_t *pI2Cx, uint8_t SlaveAddr)
{
	// The 7-bit address occupies bits 7:1 of the address byte, so bit 0 carries R/W and is the
	// only difference between the two halves of the address phase
	pI2Cx->DR = (uint8_t)((SlaveAddr << 1) & ~0x01);
}

/* @brief Sends the slave address with the R/W bit set, i.e. the read half of the address. */
static void i2c_send_address_read(I2C_RegDef_t *pI2Cx, uint8_t SlaveAddr)
{
	pI2Cx->DR = (uint8_t)((SlaveAddr << 1) | 0x01);
}

/* @brief Runs START and the address phase: SB, the address byte, ADDR, both bounded. */
static Status_t i2c_master_addr_phase(I2C_Handle_t *pI2CHandle, uint8_t SlaveAddr, uint8_t Read)
{
	//1. take the bus
	i2c_generate_start(pI2CHandle->pI2Cx);

	//2. SB confirms the START is on the wire; SCL is stretched until it is cleared
	if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_SB, I2C_TIMEOUT_LOOPS) != STATUS_OK)
	{
		return STATUS_TIMEOUT;
	}

	//3. address the slave with the R/W bit the caller asked for
	if (Read != 0U)
	{
		i2c_send_address_read(pI2CHandle->pI2Cx, SlaveAddr);
	}
	else
	{
		i2c_send_address_write(pI2CHandle->pI2Cx, SlaveAddr);
	}

	//4. ADDR confirms the slave answered, SCL is stretched until it is cleared
	if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_ADDR, I2C_TIMEOUT_LOOPS) != STATUS_OK)
	{
		return STATUS_TIMEOUT;
	}

	return STATUS_OK;
}

/* @brief Writes Len bytes to DR, waits out the last frame and releases the bus per Sr. */
static Status_t i2c_send_bytes(I2C_Handle_t *pI2CHandle, uint8_t *pBuffer, uint32_t Len, uint8_t Sr)
{
	while (Len > 0U)
	{
		//1. one byte per TXE
		if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}

		pI2CHandle->pI2Cx->DR = *pBuffer;
		pBuffer++;
		Len--;
	}

	//2. TXE and BTF together mean DR and the shift register are both empty, so the last byte
	// is really out and STOP will not truncate it
	if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS) != STATUS_OK)
	{
		return STATUS_TIMEOUT;
	}

	if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_BTF, I2C_TIMEOUT_LOOPS) != STATUS_OK)
	{
		return STATUS_TIMEOUT;
	}

	//3. release the bus unless the caller wants to continue with a repeated start
	if (Sr == I2C_DISABLE_SR)
	{
		(void)I2C_GenerateStopCondition(pI2CHandle->pI2Cx);
	}

	return STATUS_OK;
}

/* @brief Reads Len bytes from DR with NACK/STOP on the last one, then restores ACK. */
static Status_t i2c_receive_bytes(I2C_Handle_t *pI2CHandle, uint8_t *pBuffer, uint32_t Len, uint8_t Sr)
{
	uint32_t i;

	if (Len == 1U)
	{
		// A single byte has to be NACKed, and that has to happen before ADDR is cleared because
		// clearing ADDR releases SCL and the byte starts arriving
		(void)I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_DISABLE);
		i2c_clear_addr_flag(pI2CHandle);

		if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_RXNE, I2C_TIMEOUT_LOOPS) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}

		// the bus is released before DR is read, so the slave cannot send a second byte
		if (Sr == I2C_DISABLE_SR)
		{
			(void)I2C_GenerateStopCondition(pI2CHandle->pI2Cx);
		}

		*pBuffer = (uint8_t)pI2CHandle->pI2Cx->DR;
	}
	else
	{
		i2c_clear_addr_flag(pI2CHandle);

		// the ACK is cleared while two bytes are still expected, so the slave NACKs the last one
		for (i = Len; i > 0U; i--)
		{
			if (WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_RXNE, I2C_TIMEOUT_LOOPS) != STATUS_OK)
			{
				return STATUS_TIMEOUT;
			}

			if (i == 2U)
			{
				// the NACK and the STOP both belong before the last two bytes are read, so the
				// slave stops after the final one
				(void)I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_DISABLE);

				if (Sr == I2C_DISABLE_SR)
				{
					(void)I2C_GenerateStopCondition(pI2CHandle->pI2Cx);
				}
			}

			*pBuffer = (uint8_t)pI2CHandle->pI2Cx->DR;
			pBuffer++;
		}
	}

	// ACK was cleared for the last byte, so it is restored for whatever transfer comes next
	if (pI2CHandle->I2C_Config.I2C_AckControl == I2C_ACK_ENABLE)
	{
		(void)I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_ENABLE);
	}

	return STATUS_OK;
}

/* @brief Clears ADDR with the read SR1 then read SR2 sequence the reference manual requires. */
static void i2c_clear_addr_flag(I2C_Handle_t *pI2CHandle)
{
	// A single byte has to be NACKed, and that has to happen before ADDR is cleared because
	// clearing ADDR releases SCL and the byte starts arriving
	if ((pI2CHandle->pI2Cx->SR2 & (1U << I2C_SR2_MSL)) &&
		(pI2CHandle->TxRxState == I2C_BUSY_IN_RX) && (pI2CHandle->RxSize == 1))
	{
		(void)I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_DISABLE);
	}

	// ADDR stretches SCL until it is cleared, and the only way to clear it is to read SR1 and
	// then SR2; both values are discarded
	(void)pI2CHandle->pI2Cx->SR1;
	(void)pI2CHandle->pI2Cx->SR2;
}

/* @brief Moves one byte from the TX buffer to DR during an interrupt transmit. */
static void i2c_handle_txe_interrupt(I2C_Handle_t *pI2CHandle)
{
	if (pI2CHandle->TxLen > 0)
	{
		pI2CHandle->pI2Cx->DR = *pI2CHandle->pTxBuffer;
		pI2CHandle->TxLen--;
		pI2CHandle->pTxBuffer++;
	}
}

/* @brief Reads one byte from DR into the RX buffer during an interrupt receive. */
static void i2c_handle_rxne_interrupt(I2C_Handle_t *pI2CHandle)
{
	// A single byte has to be NACKed before it is received, which the address phase already did,
	// so DR is read and the reception is over
	if (pI2CHandle->RxSize == 1)
	{
		*pI2CHandle->pRxBuffer = (uint8_t)pI2CHandle->pI2Cx->DR;
		pI2CHandle->RxLen--;
	}

	// With more than one byte the ACK is cleared while two bytes are still expected, so the
	// slave NACKs the last one and stops driving the bus
	if (pI2CHandle->RxSize > 1)
	{
		if (pI2CHandle->RxLen == 2)
		{
			(void)I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_DISABLE);
		}

		*pI2CHandle->pRxBuffer = (uint8_t)pI2CHandle->pI2Cx->DR;
		pI2CHandle->pRxBuffer++;
		pI2CHandle->RxLen--;
	}

	if (pI2CHandle->RxLen == 0)
	{
		//1. The bus is released here, because after the last byte nothing else is coming
		if (pI2CHandle->Sr == I2C_DISABLE_SR)
		{
			(void)I2C_GenerateStopCondition(pI2CHandle->pI2Cx);
		}

		//2. Close the reception, which also restores ACK for the next transfer
		I2C_CloseReceiveData(pI2CHandle);

		//3. Report the end of the reception to the application
		I2C_ApplicationEventCallback(pI2CHandle, I2C_EV_RX_CMPLT);
	}
}

/* @brief True when the handle is idle and the request is complete and 7-bit addressed. */
static uint8_t i2c_it_start_valid(const I2C_Handle_t *pI2CHandle, const uint8_t *pBuffer,
	uint32_t Len, uint8_t SlaveAddr)
{
	uint8_t valid;

	valid = (uint8_t)((Len > 0U) && (pBuffer != NULL) && (SlaveAddr <= 0x7F) &&
		(pI2CHandle->TxRxState != I2C_BUSY_IN_TX) && (pI2CHandle->TxRxState != I2C_BUSY_IN_RX));

	return valid;
}

/* @brief Stops an interrupt transfer: drops the three interrupt enables and sets the state idle. */
static void i2c_close_transfer(I2C_Handle_t *pI2CHandle)
{
	// a close that left one enable set would re-enter the event handler with no transfer to serve
	i2c_interrupts_control(pI2CHandle->pI2Cx, DISABLE);

	pI2CHandle->TxRxState = I2C_READY;
}

/* @brief Arms or drops the event, buffer and error interrupt enables of CR2 as a group. */
static void i2c_interrupts_control(I2C_RegDef_t *pI2Cx, uint8_t EnorDi)
{
	// the three enables move as one group, so the mask helper writes exactly those bits
	(void)PeriControlMask(&pI2Cx->CR2, (1U << I2C_CR2_ITEVTEN) | (1U << I2C_CR2_ITBUFEN) |
		(1U << I2C_CR2_ITERREN), EnorDi);
}
