/**
 * @file    stm32f446xx_i2c_driver.c
 * @brief   STM32F446RE I2C driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_i2c_driver.h"

#include <stdbool.h>

static void i2c_generate_start(I2C_RegDef_t *pI2Cx);
static void i2c_send_address_write(I2C_RegDef_t *pI2Cx, uint8_t SlaveAddr);
static void i2c_send_address_read(I2C_RegDef_t *pI2Cx, uint8_t SlaveAddr);
static Status_t i2c_master_addr_phase(I2C_Handle_t *pI2CHandle, uint8_t SlaveAddr, uint8_t Read);
static Status_t i2c_send_bytes(I2C_Handle_t *pI2CHandle, uint8_t *pBuffer, uint32_t Len, uint8_t Sr);
static Status_t i2c_receive_bytes(I2C_Handle_t *pI2CHandle, uint8_t *pBuffer, uint32_t Len, uint8_t Sr);
static void i2c_clear_addr_flag(I2C_Handle_t *pI2CHandle);
static void i2c_handle_txe_interrupt(I2C_Handle_t *pI2CHandle);
static void i2c_handle_rxne_interrupt(I2C_Handle_t *pI2CHandle);
static Status_t i2c_close_transfer(I2C_Handle_t *pI2CHandle);
static Status_t i2c_interrupts_control(I2C_RegDef_t *pI2Cx, uint8_t EnorDi);
static bool i2c_instance_valid(const I2C_RegDef_t *pI2Cx);
static bool i2c_sr_valid(uint8_t Sr);
static void i2c_notify(I2C_Handle_t *pI2CHandle, uint8_t AppEv);
static void i2c_abort_master(I2C_Handle_t *pI2CHandle);
static Status_t i2c_wait_addr(I2C_Handle_t *pI2CHandle);

/* One entry per instance: I2C1, I2C2 and I2C3 all hang on APB1 */

static const PeriClock_t sI2cClockTable[] =
{
	{ I2C1, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_I2C1EN, RCC_APB1RSTR_I2C1RST },
	{ I2C2, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_I2C2EN, RCC_APB1RSTR_I2C2RST },
	{ I2C3, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_I2C3EN, RCC_APB1RSTR_I2C3RST },
};

Status_t I2C_PeriClockControl(I2C_RegDef_t *pI2Cx, uint8_t EnorDi)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (!i2c_instance_valid(pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPH_CLOCK_CONTROL(sI2cClockTable, pI2Cx, EnorDi);
}

Status_t I2C_Init(I2C_Handle_t *pI2CHandle)
{
	Status_t ret;
	uint32_t tempreg = 0U;
	uint32_t pclk1;
	uint32_t ccr_value;
	uint32_t speed;
	uint32_t duty;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	speed = pI2CHandle->I2C_Config.I2C_SCLSpeed;
	duty = pI2CHandle->I2C_Config.I2C_FMDutyCycle;
	if ((speed != I2C_SCL_SPEED_SM) && (speed != I2C_SCL_SPEED_FM2K) &&
			(speed != I2C_SCL_SPEED_FM4K))
	{
		return STATUS_INVALID_PARAM;
	}

	if ((pI2CHandle->I2C_Config.I2C_DeviceAddress > 0x7FU) ||
			(pI2CHandle->I2C_Config.I2C_AckControl > I2C_ACK_ENABLE) ||
			(duty > I2C_FM_DUTY_16_9))
	{
		return STATUS_INVALID_PARAM;
	}

	pclk1 = RCC_GetPCLK1Value();
	if (pclk1 == 0U)
	{
		return STATUS_ERROR;
	}

	// Compute the 12-bit CCR divisor in 32-bit arithmetic before narrowing; a value
	// the field cannot hold is rejected rather than truncated into another SCL speed.
	if (speed <= I2C_SCL_SPEED_SM)
	{
		ccr_value = pclk1 / (2U * speed);
	}
	else if (duty == I2C_FM_DUTY_2)
	{
		ccr_value = pclk1 / (3U * speed);
	}
	else
	{
		ccr_value = pclk1 / (25U * speed);
	}

	if ((ccr_value == 0U) || (ccr_value > 0x0FFFU))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. The clock must run before any register write.
	ret = I2C_PeriClockControl(pI2CHandle->pI2Cx, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. PE must be cleared before CR1, OAR1, CCR and TRISE are reconfigured.
	ret = PeriEnable(&pI2CHandle->pI2Cx->CR1, I2C_CR1_PE, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. ACK decides whether the peripheral answers its own address and received bytes.
	tempreg = (uint32_t)(pI2CHandle->I2C_Config.I2C_AckControl & 0x01U) << I2C_CR1_ACK;
	pI2CHandle->pI2Cx->CR1 = tempreg;

	//4. CR2 FREQ is the APB1 clock in MHz.
	pI2CHandle->pI2Cx->CR2 = (pclk1 / 1000000U) & 0x3FU;

	//5. OAR1 holds the 7-bit own address and the reserved bit 14.
	tempreg = ((uint32_t)pI2CHandle->I2C_Config.I2C_DeviceAddress << I2C_OAR1_ADD71) |
		(1U << I2C_OAR1_RESERVED14);
	pI2CHandle->pI2Cx->OAR1 = tempreg;

	//6. CCR holds the clock divisor and fast-mode settings.
	tempreg = ccr_value;
	if (speed > I2C_SCL_SPEED_SM)
	{
		tempreg |= (1U << I2C_CCR_FS);
		tempreg |= (uint32_t)(duty & 0x01U) << I2C_CCR_DUTY;
	}
	pI2CHandle->pI2Cx->CCR = tempreg;

	//7. TRISE is the maximum SCL rise time in peripheral clocks plus one.
	if (speed <= I2C_SCL_SPEED_SM)
	{
		tempreg = (pclk1 / 1000000U) + 1U;
	}
	else
	{
		tempreg = (((pclk1 / 1000U) * 300U) / 1000000U) + 1U;
	}
	pI2CHandle->pI2Cx->TRISE = (tempreg & 0x3FU);

	return STATUS_OK;
}

Status_t I2C_SlaveInit(I2C_Handle_t *pI2CHandle)
{
	uint8_t addr;
	Status_t ret;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	addr = pI2CHandle->I2C_Config.I2C_DeviceAddress;
	if (addr > 0x7FU)
	{
		return STATUS_INVALID_PARAM;
	}

	ret = I2C_PeriClockControl(pI2CHandle->pI2Cx, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//1. PE must be 0 for OAR1 and CR1 writes.
	ret = PeriEnable(&pI2CHandle->pI2Cx->CR1, I2C_CR1_PE, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. Write the 7-bit own address field.
	ret = ModifyField(&pI2CHandle->pI2Cx->OAR1, I2C_OAR1_ADD71, 7U, addr);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. Reserved bit 14 must read as one.
	ret = PeriEnable(&pI2CHandle->pI2Cx->OAR1, I2C_OAR1_RESERVED14, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//4. ACK on and arm the event/buffer/error interrupts.
	ret = I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = i2c_interrupts_control(pI2CHandle->pI2Cx, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//5. Enable the peripheral last.
	return PeriEnable(&pI2CHandle->pI2Cx->CR1, I2C_CR1_PE, ENABLE);
}

Status_t I2C_DeInit(I2C_RegDef_t *pI2Cx)
{
	if (!i2c_instance_valid(pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPH_RESET(sI2cClockTable, pI2Cx);
}

Status_t I2C_PeripheralControl(I2C_RegDef_t *pI2Cx, uint8_t EnOrDi)
{
	if (!i2c_instance_valid(pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pI2Cx->CR1, I2C_CR1_PE, EnOrDi);
}

Status_t I2C_ManageAcking(I2C_RegDef_t *pI2Cx, uint8_t EnorDi)
{
	if (!i2c_instance_valid(pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pI2Cx->CR1, I2C_CR1_ACK, EnorDi);
}

Status_t I2C_NoiseFilterConfig(I2C_RegDef_t *pI2Cx, uint8_t DNF, uint8_t AnOff)
{
	if (!i2c_instance_valid(pI2Cx) || (DNF > 0x0FU) ||
			((AnOff != ENABLE) && (AnOff != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	// FLTR is write-only: DNF in bits 3:0, ANOFF in bit 4.
	pI2Cx->FLTR = (uint32_t)(DNF | ((AnOff != 0U ? 1U : 0U) << I2C_FLTR_ANOFF));
	return STATUS_OK;
}

Status_t I2C_AddressingMode(I2C_RegDef_t *pI2Cx, uint8_t Mode)
{
	if (!i2c_instance_valid(pI2Cx) || (Mode > I2C_ADDRESSING_10BIT))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pI2Cx->OAR1, I2C_OAR1_ADDMODE, Mode);
}

Status_t I2C_DMAEnable(I2C_RegDef_t *pI2Cx, uint8_t EnorDi)
{
	if (!i2c_instance_valid(pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pI2Cx->CR2, I2C_CR2_DMAEN, EnorDi);
}

Status_t I2C_MasterSendData(I2C_Handle_t *pI2CHandle, uint8_t *pTxBuffer, uint32_t Len,
						uint8_t SlaveAddr, uint8_t Sr)
{
	Status_t ret;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx) ||
			(Len == 0U) || (pTxBuffer == NULL) || (SlaveAddr > 0x7FU) || !i2c_sr_valid(Sr))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = i2c_master_addr_phase(pI2CHandle, SlaveAddr, 0U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	i2c_clear_addr_flag(pI2CHandle);
	return i2c_send_bytes(pI2CHandle, pTxBuffer, Len, Sr);
}

Status_t I2C_MasterReceiveData(I2C_Handle_t *pI2CHandle, uint8_t *pRxBuffer, uint32_t Len,
						 uint8_t SlaveAddr, uint8_t Sr)
{
	Status_t ret;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx) ||
			(Len == 0U) || (pRxBuffer == NULL) || (SlaveAddr > 0x7FU) || !i2c_sr_valid(Sr))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = i2c_master_addr_phase(pI2CHandle, SlaveAddr, 1U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return i2c_receive_bytes(pI2CHandle, pRxBuffer, Len, Sr);
}

Status_t I2C_MemWrite(I2C_Handle_t *pI2CHandle, uint8_t SlaveAddr,
						uint16_t MemAddress, uint8_t MemAddrSize,
						uint8_t *pData, uint32_t DataLen)
{
	Status_t ret;
	I2C_RegDef_t *pI2Cx;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx) ||
			(pData == NULL) || (DataLen == 0U) || (SlaveAddr > 0x7FU) ||
			((MemAddrSize != 1U) && (MemAddrSize != 2U)))
	{
		return STATUS_INVALID_PARAM;
	}

	pI2Cx = pI2CHandle->pI2Cx;
	ret = i2c_master_addr_phase(pI2CHandle, SlaveAddr, 0U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	i2c_clear_addr_flag(pI2CHandle);

	if (MemAddrSize == 2U)
	{
		ret = WaitForFlagSet(&pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			i2c_abort_master(pI2CHandle);
			return ret;
		}
		pI2Cx->DR = (uint8_t)(MemAddress >> 8);
	}

	ret = WaitForFlagSet(&pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		i2c_abort_master(pI2CHandle);
		return ret;
	}
	pI2Cx->DR = (uint8_t)(MemAddress & 0xFFU);

	return i2c_send_bytes(pI2CHandle, pData, DataLen, I2C_DISABLE_SR);
}

Status_t I2C_MemRead(I2C_Handle_t *pI2CHandle, uint8_t SlaveAddr,
						uint16_t MemAddress, uint8_t MemAddrSize,
						uint8_t *pData, uint32_t DataLen)
{
	Status_t ret;
	I2C_RegDef_t *pI2Cx;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx) ||
			(pData == NULL) || (DataLen == 0U) || (SlaveAddr > 0x7FU) ||
			((MemAddrSize != 1U) && (MemAddrSize != 2U)))
	{
		return STATUS_INVALID_PARAM;
	}

	pI2Cx = pI2CHandle->pI2Cx;
	ret = i2c_master_addr_phase(pI2CHandle, SlaveAddr, 0U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	i2c_clear_addr_flag(pI2CHandle);

	if (MemAddrSize == 2U)
	{
		ret = WaitForFlagSet(&pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			i2c_abort_master(pI2CHandle);
			return ret;
		}
		pI2Cx->DR = (uint8_t)(MemAddress >> 8);
	}

	ret = WaitForFlagSet(&pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		i2c_abort_master(pI2CHandle);
		return ret;
	}
	pI2Cx->DR = (uint8_t)(MemAddress & 0xFFU);

	// BTF says the address byte left the peripheral before the repeated START.
	ret = WaitForFlagSet(&pI2Cx->SR1, I2C_FLAG_BTF, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		i2c_abort_master(pI2CHandle);
		return ret;
	}

	ret = i2c_master_addr_phase(pI2CHandle, SlaveAddr, 1U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return i2c_receive_bytes(pI2CHandle, pData, DataLen, I2C_DISABLE_SR);
}

Status_t I2C_GenerateStopCondition(I2C_RegDef_t *pI2Cx)
{
	if (!i2c_instance_valid(pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pI2Cx->CR1, I2C_CR1_STOP, ENABLE);
}

Status_t I2C_MasterSendDataIT(I2C_Handle_t *pI2CHandle, uint8_t *pTxBuffer, uint32_t Len,
							 uint8_t SlaveAddr, uint8_t Sr)
{
	uint32_t primask;
	Status_t ret;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx) ||
			(pTxBuffer == NULL) || (Len == 0U) || (SlaveAddr > 0x7FU) || !i2c_sr_valid(Sr))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (pI2CHandle->TxRxState != I2C_READY)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	pI2CHandle->pTxBuffer = pTxBuffer;
	pI2CHandle->TxLen = Len;
	pI2CHandle->DevAddr = SlaveAddr;
	pI2CHandle->Sr = Sr;
	pI2CHandle->TxRxState = I2C_BUSY_IN_TX;

	i2c_generate_start(pI2CHandle->pI2Cx);
	ret = i2c_interrupts_control(pI2CHandle->pI2Cx, ENABLE);
	if (ret != STATUS_OK)
	{
		i2c_abort_master(pI2CHandle);
		pI2CHandle->TxRxState = I2C_READY;
		pI2CHandle->pTxBuffer = NULL;
		pI2CHandle->TxLen = 0U;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t I2C_MasterReceiveDataIT(I2C_Handle_t *pI2CHandle, uint8_t *pRxBuffer, uint32_t Len,
								uint8_t SlaveAddr, uint8_t Sr)
{
	uint32_t primask;
	Status_t ret;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx) ||
			(pRxBuffer == NULL) || (Len == 0U) || (SlaveAddr > 0x7FU) || !i2c_sr_valid(Sr))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (pI2CHandle->TxRxState != I2C_READY)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	pI2CHandle->pRxBuffer = pRxBuffer;
	pI2CHandle->RxLen = Len;
	pI2CHandle->RxSize = Len;
	pI2CHandle->DevAddr = SlaveAddr;
	pI2CHandle->Sr = Sr;
	pI2CHandle->TxRxState = I2C_BUSY_IN_RX;

	i2c_generate_start(pI2CHandle->pI2Cx);
	ret = i2c_interrupts_control(pI2CHandle->pI2Cx, ENABLE);
	if (ret != STATUS_OK)
	{
		i2c_abort_master(pI2CHandle);
		pI2CHandle->TxRxState = I2C_READY;
		pI2CHandle->pRxBuffer = NULL;
		pI2CHandle->RxLen = 0U;
		pI2CHandle->RxSize = 0U;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t I2C_CloseSendData(I2C_Handle_t *pI2CHandle)
{
	Status_t ret;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = i2c_close_transfer(pI2CHandle);
	pI2CHandle->pTxBuffer = NULL;
	pI2CHandle->TxLen = 0U;
	return ret;
}

Status_t I2C_CloseReceiveData(I2C_Handle_t *pI2CHandle)
{
	Status_t ret;
	Status_t ack_ret = STATUS_OK;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = i2c_close_transfer(pI2CHandle);
	pI2CHandle->pRxBuffer = NULL;
	pI2CHandle->RxLen = 0U;
	pI2CHandle->RxSize = 0U;

	if (pI2CHandle->I2C_Config.I2C_AckControl == I2C_ACK_ENABLE)
	{
		ack_ret = I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_ENABLE);
	}

	return (ret == STATUS_OK) ? ack_ret : ret;
}

Status_t I2C_SlaveSendData(I2C_RegDef_t *pI2C, uint8_t data)
{
	if (!i2c_instance_valid(pI2C))
	{
		return STATUS_INVALID_PARAM;
	}

	pI2C->DR = data;
	return STATUS_OK;
}

uint8_t I2C_SlaveReceiveData(I2C_RegDef_t *pI2C)
{
	if (!i2c_instance_valid(pI2C))
	{
		return I2C_DATA_INVALID;
	}

	return (uint8_t)pI2C->DR;
}

Status_t I2C_SlaveEnableDisableCallbackEvents(I2C_RegDef_t *pI2Cx, uint8_t EnorDi)
{
	if (!i2c_instance_valid(pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	return i2c_interrupts_control(pI2Cx, EnorDi);
}

Status_t I2C_ClearFlag(I2C_RegDef_t *pI2Cx, uint32_t Flag)
{
	uint32_t writable;

	if (!i2c_instance_valid(pI2Cx) || (Flag == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// SB, ADDR, BTF, STOPF, RXNE and TXE clear on specific register accesses.
	writable = Flag & ~(I2C_FLAG_SB | I2C_FLAG_ADDR | I2C_FLAG_BTF |
		I2C_FLAG_STOPF | I2C_FLAG_RXNE | I2C_FLAG_TXE);
	if (writable == 0U)
	{
		return STATUS_OK;
	}

	return ClearFlag(&pI2Cx->SR1, writable);
}

void I2C_EV_IRQHandling(I2C_Handle_t *pI2CHandle)
{
	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx))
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

					(void)I2C_CloseSendData(pI2CHandle);
					i2c_notify(pI2CHandle, I2C_EV_TX_CMPLT);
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

		i2c_notify(pI2CHandle, I2C_EV_STOP);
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
				i2c_notify(pI2CHandle, I2C_EV_DATA_REQ);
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
				i2c_notify(pI2CHandle, I2C_EV_DATA_RCV);
			}
		}
	}
}

void I2C_ER_IRQHandling(I2C_Handle_t *pI2CHandle)
{
	uint32_t temp1, temp2;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx))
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
		i2c_notify(pI2CHandle, I2C_ERROR_BERR);
	}

	//2. ARLO: another master won the bus while this one was still addressing
	temp1 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_ARLO);
	if (temp1 && temp2)
	{
		(void)ClearBits(&pI2CHandle->pI2Cx->SR1, (1U << I2C_SR1_ARLO));
		i2c_notify(pI2CHandle, I2C_ERROR_ARLO);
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
			(void)I2C_CloseSendData(pI2CHandle);
		}
		else if (pI2CHandle->TxRxState == I2C_BUSY_IN_RX)
		{
			(void)I2C_CloseReceiveData(pI2CHandle);
		}

		i2c_notify(pI2CHandle, I2C_ERROR_AF);
	}

	//4. OVR: a byte arrived while RXNE was still set, so the previous one was lost
	temp1 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_OVR);
	if (temp1 && temp2)
	{
		(void)ClearBits(&pI2CHandle->pI2Cx->SR1, (1U << I2C_SR1_OVR));
		i2c_notify(pI2CHandle, I2C_ERROR_OVR);
	}

	//5. TIMEOUT: SCL was held low for 25 ms, which means the slave is stuck
	temp1 = pI2CHandle->pI2Cx->SR1 & (1U << I2C_SR1_TIMEOUT);
	if (temp1 && temp2)
	{
		(void)ClearBits(&pI2CHandle->pI2Cx->SR1, (1U << I2C_SR1_TIMEOUT));
		i2c_notify(pI2CHandle, I2C_ERROR_TIMEOUT);
	}
}

__weak void I2C_ApplicationEventCallback(I2C_Handle_t *pI2CHandle, uint8_t AppEv)
{
	// The weak default body: the application overrides this function to receive the events. Both
	// parameters are unused here, so they are discarded to keep -Wunused-parameter clean
	(void)pI2CHandle;
	(void)AppEv;
}

Status_t I2C_RegisterEventCallback(I2C_Handle_t *pI2CHandle, I2C_EventCallback_t pCallback,
	void *pUserContext)
{
	uint32_t primask;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	pI2CHandle->EventCallback = pCallback;
	pI2CHandle->UserContext = (pCallback != NULL) ? pUserContext : NULL;
	Driver_ExitCriticalSection(primask);
	return STATUS_OK;
}

uint8_t I2C_IsBusBusy(I2C_RegDef_t *pI2Cx)
{
	if (!i2c_instance_valid(pI2Cx))
	{
		return (uint8_t)FLAG_RESET;
	}

	if ((pI2Cx->SR2 & (1U << I2C_SR2_BUSY)) != 0U)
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

/* @brief Sends the slave address with the R/W bit cleared (write half). */
static void i2c_send_address_write(I2C_RegDef_t *pI2Cx, uint8_t SlaveAddr)
{
	pI2Cx->DR = (uint8_t)(((uint32_t)SlaveAddr << 1U) & ~0x01U);
}

/* @brief Sends the slave address with the R/W bit set (read half). */
static void i2c_send_address_read(I2C_RegDef_t *pI2Cx, uint8_t SlaveAddr)
{
	pI2Cx->DR = (uint8_t)(((uint32_t)SlaveAddr << 1U) | 0x01U);
}

/* @brief Releases the bus after an error or timeout and restores the configured ACK. */
static void i2c_abort_master(I2C_Handle_t *pI2CHandle)
{
	I2C_RegDef_t *pI2Cx;

	if ((pI2CHandle == NULL) || !i2c_instance_valid(pI2CHandle->pI2Cx))
	{
		return;
	}

	pI2Cx = pI2CHandle->pI2Cx;
	// AF is rc_w0; clear it so the next transfer does not observe a stale NACK.
	(void)ClearBits(&pI2Cx->SR1, (1U << I2C_SR1_AF));
	if ((pI2Cx->SR2 & (1U << I2C_SR2_MSL)) != 0U)
	{
		(void)PeriEnable(&pI2Cx->CR1, I2C_CR1_STOP, ENABLE);
	}

	if (pI2CHandle->I2C_Config.I2C_AckControl == I2C_ACK_ENABLE)
	{
		(void)PeriEnable(&pI2Cx->CR1, I2C_CR1_ACK, ENABLE);
	}
}

/* @brief Waits for ADDR while detecting an address NACK (AF). */
static Status_t i2c_wait_addr(I2C_Handle_t *pI2CHandle)
{
	uint32_t timeout = I2C_TIMEOUT_LOOPS;
	I2C_RegDef_t *pI2Cx = pI2CHandle->pI2Cx;

	while (timeout > 0U)
	{
		uint32_t sr1 = pI2Cx->SR1;

		if ((sr1 & I2C_FLAG_ADDR) != 0U)
		{
			return STATUS_OK;
		}

		if ((sr1 & I2C_FLAG_AF) != 0U)
		{
			(void)ClearBits(&pI2Cx->SR1, (1U << I2C_SR1_AF));
			if ((pI2Cx->SR2 & (1U << I2C_SR2_MSL)) != 0U)
			{
				(void)PeriEnable(&pI2Cx->CR1, I2C_CR1_STOP, ENABLE);
			}
			return STATUS_ERROR;
		}

		timeout--;
	}

	i2c_abort_master(pI2CHandle);
	return STATUS_TIMEOUT;
}

/* @brief Runs START and the address phase: SB, address byte, ADDR/AF, all bounded. */
static Status_t i2c_master_addr_phase(I2C_Handle_t *pI2CHandle, uint8_t SlaveAddr, uint8_t Read)
{
	Status_t ret;

	i2c_generate_start(pI2CHandle->pI2Cx);

	ret = WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_SB, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		i2c_abort_master(pI2CHandle);
		return ret;
	}

	if (Read != 0U)
	{
		i2c_send_address_read(pI2CHandle->pI2Cx, SlaveAddr);
	}
	else
	{
		i2c_send_address_write(pI2CHandle->pI2Cx, SlaveAddr);
	}

	return i2c_wait_addr(pI2CHandle);
}

/* @brief Writes Len bytes to DR, waits out the last frame, and releases the bus per Sr. */
static Status_t i2c_send_bytes(I2C_Handle_t *pI2CHandle, uint8_t *pBuffer, uint32_t Len, uint8_t Sr)
{
	Status_t ret;

	while (Len > 0U)
	{
		ret = WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			i2c_abort_master(pI2CHandle);
			return ret;
		}

		pI2CHandle->pI2Cx->DR = *pBuffer;
		pBuffer++;
		Len--;
	}

	ret = WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		i2c_abort_master(pI2CHandle);
		return ret;
	}

	ret = WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_BTF, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		i2c_abort_master(pI2CHandle);
		return ret;
	}

	if ((Sr == I2C_DISABLE_SR) && (I2C_GenerateStopCondition(pI2CHandle->pI2Cx) != STATUS_OK))
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

/* @brief Reads Len bytes from DR with NACK/STOP on the last one, then restores ACK. */
static Status_t i2c_receive_bytes(I2C_Handle_t *pI2CHandle, uint8_t *pBuffer, uint32_t Len, uint8_t Sr)
{
	uint32_t i;
	Status_t ret = STATUS_OK;

	if (Len == 1U)
	{
		(void)I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_DISABLE);
		i2c_clear_addr_flag(pI2CHandle);

		ret = WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_RXNE, I2C_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			i2c_abort_master(pI2CHandle);
			return ret;
		}

		if ((Sr == I2C_DISABLE_SR) &&
				(I2C_GenerateStopCondition(pI2CHandle->pI2Cx) != STATUS_OK))
		{
			i2c_abort_master(pI2CHandle);
			return STATUS_ERROR;
		}

		*pBuffer = (uint8_t)pI2CHandle->pI2Cx->DR;
	}
	else
	{
		i2c_clear_addr_flag(pI2CHandle);

		for (i = Len; i > 0U; i--)
		{
			ret = WaitForFlagSet(&pI2CHandle->pI2Cx->SR1, I2C_FLAG_RXNE, I2C_TIMEOUT_LOOPS);
			if (ret != STATUS_OK)
			{
				i2c_abort_master(pI2CHandle);
				return ret;
			}

			if (i == 2U)
			{
				(void)I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_DISABLE);
				if ((Sr == I2C_DISABLE_SR) &&
						(I2C_GenerateStopCondition(pI2CHandle->pI2Cx) != STATUS_OK))
				{
					i2c_abort_master(pI2CHandle);
					return STATUS_ERROR;
				}
			}

			*pBuffer = (uint8_t)pI2CHandle->pI2Cx->DR;
			pBuffer++;
		}
	}

	if (pI2CHandle->I2C_Config.I2C_AckControl == I2C_ACK_ENABLE)
	{
		if (I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_ENABLE) != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}

	return STATUS_OK;
}

/* @brief Clears ADDR with the read SR1 then read SR2 sequence the RM requires. */
static void i2c_clear_addr_flag(I2C_Handle_t *pI2CHandle)
{
	if ((pI2CHandle->pI2Cx->SR2 & (1U << I2C_SR2_MSL)) &&
		(pI2CHandle->TxRxState == I2C_BUSY_IN_RX) && (pI2CHandle->RxSize == 1U))
	{
		(void)I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_DISABLE);
	}

	(void)pI2CHandle->pI2Cx->SR1;
	(void)pI2CHandle->pI2Cx->SR2;
}

/* @brief Moves one byte from the TX buffer to DR during an interrupt transmit. */
static void i2c_handle_txe_interrupt(I2C_Handle_t *pI2CHandle)
{
	if (pI2CHandle->TxLen > 0U)
	{
		pI2CHandle->pI2Cx->DR = *pI2CHandle->pTxBuffer;
		pI2CHandle->TxLen--;
		pI2CHandle->pTxBuffer++;
	}
}

/* @brief Reads one byte from DR into the RX buffer during an interrupt receive. */
static void i2c_handle_rxne_interrupt(I2C_Handle_t *pI2CHandle)
{
	if (pI2CHandle->RxSize == 1U)
	{
		*pI2CHandle->pRxBuffer = (uint8_t)pI2CHandle->pI2Cx->DR;
		pI2CHandle->RxLen--;
	}

	if (pI2CHandle->RxSize > 1U)
	{
		if (pI2CHandle->RxLen == 2U)
		{
			(void)I2C_ManageAcking(pI2CHandle->pI2Cx, I2C_ACK_DISABLE);
		}

		*pI2CHandle->pRxBuffer = (uint8_t)pI2CHandle->pI2Cx->DR;
		pI2CHandle->pRxBuffer++;
		pI2CHandle->RxLen--;
	}

	if (pI2CHandle->RxLen == 0U)
	{
		if (pI2CHandle->Sr == I2C_DISABLE_SR)
		{
			(void)I2C_GenerateStopCondition(pI2CHandle->pI2Cx);
		}

		(void)I2C_CloseReceiveData(pI2CHandle);
		i2c_notify(pI2CHandle, I2C_EV_RX_CMPLT);
	}
}

/* @brief Stops an interrupt transfer and sets the state idle under a critical section. */
static Status_t i2c_close_transfer(I2C_Handle_t *pI2CHandle)
{
	uint32_t primask;
	Status_t ret;

	primask = Driver_EnterCriticalSection();
	ret = i2c_interrupts_control(pI2CHandle->pI2Cx, DISABLE);
	pI2CHandle->TxRxState = I2C_READY;
	Driver_ExitCriticalSection(primask);

	return ret;
}

/* @brief Arms or drops the event, buffer and error interrupts as a group. */
static Status_t i2c_interrupts_control(I2C_RegDef_t *pI2Cx, uint8_t EnorDi)
{
	return PeriControlMask(&pI2Cx->CR2, (1U << I2C_CR2_ITEVTEN) | (1U << I2C_CR2_ITBUFEN) |
		(1U << I2C_CR2_ITERREN), EnorDi);
}

/* @brief Reports whether pI2Cx names one of I2C1..I2C3. */
static bool i2c_instance_valid(const I2C_RegDef_t *pI2Cx)
{
	uint32_t i;

	if (pI2Cx == NULL)
	{
		return false;
	}

	for (i = 0U; i < (sizeof(sI2cClockTable) / sizeof(sI2cClockTable[0])); i++)
	{
		if (pI2Cx == (const I2C_RegDef_t *)sI2cClockTable[i].pPeriph)
		{
			return true;
		}
	}

	return false;
}

/* @brief True when Sr is one of the two repeated-start selector values. */
static bool i2c_sr_valid(uint8_t Sr)
{
	return (Sr == I2C_DISABLE_SR) || (Sr == I2C_ENABLE_SR);
}

/* @brief Dispatches an event to the registered callback or the weak fallback. */
static void i2c_notify(I2C_Handle_t *pI2CHandle, uint8_t AppEv)
{
	if (pI2CHandle->EventCallback != NULL)
	{
		pI2CHandle->EventCallback(pI2CHandle->UserContext, pI2CHandle, AppEv);
	}
	else
	{
		I2C_ApplicationEventCallback(pI2CHandle, AppEv);
	}
}
