/**
 * @file    stm32f446xx_i2c_driver.c
 * @brief   STM32F446RE I2C driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_i2c_driver.h"

#include <stdbool.h>

static Status_t i2c_config_ccr(const I2C_Config_t *config, uint32_t *pclk1_out, uint32_t *ccr_out);
static Status_t i2c_master_addr_phase(I2C_Handle_t *i2c_handle, uint8_t slave_addr, uint8_t is_read);
static Status_t i2c_send_bytes(I2C_Handle_t *i2c_handle, uint8_t *buffer, uint32_t len, uint8_t sr);
static Status_t i2c_receive_bytes(I2C_Handle_t *i2c_handle, uint8_t *buffer, uint32_t len, uint8_t sr);
static void i2c_clear_addr_flag(I2C_Handle_t *i2c_handle);
static void i2c_handle_txe_interrupt(I2C_Handle_t *i2c_handle);
static void i2c_handle_rxne_interrupt(I2C_Handle_t *i2c_handle);
static Status_t i2c_close_transfer(I2C_Handle_t *i2c_handle);
static Status_t i2c_interrupts_control(I2C_RegDef_t *i2c_regs, uint8_t enable);
static bool i2c_instance_valid(const I2C_RegDef_t *i2c_regs);
static bool i2c_sr_valid(uint8_t sr);
static void i2c_notify(I2C_Handle_t *i2c_handle, uint8_t event);
static Status_t i2c_wait_addr(I2C_Handle_t *i2c_handle);

/* One entry per instance: I2C1, I2C2 and I2C3 all hang on APB1 */

static const PeripheralClock_t sI2cClockTable[] =
{
	{ I2C1, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_I2C1EN, RCC_APB1RSTR_I2C1RST },
	{ I2C2, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_I2C2EN, RCC_APB1RSTR_I2C2RST },
	{ I2C3, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_I2C3EN, RCC_APB1RSTR_I2C3RST },
};

Status_t I2C_PeripheralClockControl(I2C_RegDef_t *i2c_regs, uint8_t enable)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (!i2c_instance_valid(i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPHERAL_CLOCK_CONTROL(sI2cClockTable, i2c_regs, enable);
}

static Status_t i2c_config_ccr(const I2C_Config_t *config, uint32_t *pclk1_out, uint32_t *ccr_out)
{
	uint32_t pclk1;
	uint32_t ccr_value;
	uint32_t speed;
	uint32_t duty;

	if ((config == NULL) || (pclk1_out == NULL) || (ccr_out == NULL))
	{
		return STATUS_INVALID_PARAM;
	}

	speed = config->scl_speed;
	duty = config->fm_duty_cycle;
	if ((speed != I2C_SCL_SPEED_SM) && (speed != I2C_SCL_SPEED_FM2K) &&
			(speed != I2C_SCL_SPEED_FM4K))
	{
		return STATUS_INVALID_PARAM;
	}

	if ((config->device_address > 0x7FU) ||
			(config->ack_control > I2C_ACK_ENABLE) ||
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

	*pclk1_out = pclk1;
	*ccr_out = ccr_value;
	return STATUS_OK;
}

Status_t I2C_ValidateConfig(const I2C_Config_t *config)
{
	uint32_t pclk1;
	uint32_t ccr_value;

	return i2c_config_ccr(config, &pclk1, &ccr_value);
}

Status_t I2C_Init(I2C_Handle_t *i2c_handle)
{
	Status_t ret;
	uint32_t tempreg = 0U;
	uint32_t pclk1;
	uint32_t ccr_value;
	uint32_t speed;
	uint32_t duty;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = i2c_config_ccr(&i2c_handle->config, &pclk1, &ccr_value);
	if (ret != STATUS_OK)
	{
		return ret;
	}
	speed = i2c_handle->config.scl_speed;
	duty = i2c_handle->config.fm_duty_cycle;

	//1. The clock must run before any register write.
	ret = I2C_PeripheralClockControl(i2c_handle->i2c_regs, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. PE must be cleared before CR1, OAR1, CCR and TRISE are reconfigured.
	ret = PeripheralEnable(&i2c_handle->i2c_regs->CR1, I2C_CR1_PE, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. ACK decides whether the peripheral answers its own address and received bytes.
	tempreg = (uint32_t)(i2c_handle->config.ack_control & 0x01U) << I2C_CR1_ACK;
	i2c_handle->i2c_regs->CR1 = tempreg;

	//4. CR2 FREQ is the APB1 clock in MHz.
	i2c_handle->i2c_regs->CR2 = (pclk1 / 1000000U) & 0x3FU;

	//5. OAR1 holds the 7-bit own address and the reserved bit 14.
	tempreg = ((uint32_t)i2c_handle->config.device_address << I2C_OAR1_ADD71) |
		(1U << I2C_OAR1_RESERVED14);
	i2c_handle->i2c_regs->OAR1 = tempreg;

	//6. CCR holds the clock divisor and fast-mode settings.
	tempreg = ccr_value;
	if (speed > I2C_SCL_SPEED_SM)
	{
		tempreg |= (1U << I2C_CCR_FS);
		tempreg |= (uint32_t)(duty & 0x01U) << I2C_CCR_DUTY;
	}
	i2c_handle->i2c_regs->CCR = tempreg;

	//7. TRISE is the maximum SCL rise time in peripheral clocks plus one.
	if (speed <= I2C_SCL_SPEED_SM)
	{
		tempreg = (pclk1 / 1000000U) + 1U;
	}
	else
	{
		tempreg = (((pclk1 / 1000U) * 300U) / 1000000U) + 1U;
	}
	i2c_handle->i2c_regs->TRISE = (tempreg & 0x3FU);

	return STATUS_OK;
}

Status_t I2C_SlaveInit(I2C_Handle_t *i2c_handle)
{
	uint8_t addr;
	Status_t ret;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	addr = i2c_handle->config.device_address;
	if (addr > 0x7FU)
	{
		return STATUS_INVALID_PARAM;
	}

	ret = I2C_PeripheralClockControl(i2c_handle->i2c_regs, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//1. PE must be 0 for OAR1 and CR1 writes.
	ret = PeripheralEnable(&i2c_handle->i2c_regs->CR1, I2C_CR1_PE, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. Write the 7-bit own address field.
	ret = ModifyField(&i2c_handle->i2c_regs->OAR1, I2C_OAR1_ADD71, 7U, addr);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. reserved bit 14 must read as one.
	ret = PeripheralEnable(&i2c_handle->i2c_regs->OAR1, I2C_OAR1_RESERVED14, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//4. ACK on and arm the event/buffer/error interrupts.
	ret = I2C_ManageAcking(i2c_handle->i2c_regs, I2C_ACK_ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = i2c_interrupts_control(i2c_handle->i2c_regs, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//5. Enable the peripheral last.
	return PeripheralEnable(&i2c_handle->i2c_regs->CR1, I2C_CR1_PE, ENABLE);
}

Status_t I2C_DeInit(I2C_RegDef_t *i2c_regs)
{
	if (!i2c_instance_valid(i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPHERAL_RESET(sI2cClockTable, i2c_regs);
}

Status_t I2C_PeripheralControl(I2C_RegDef_t *i2c_regs, uint8_t enable)
{
	if (!i2c_instance_valid(i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&i2c_regs->CR1, I2C_CR1_PE, enable);
}

Status_t I2C_ManageAcking(I2C_RegDef_t *i2c_regs, uint8_t enable)
{
	if (!i2c_instance_valid(i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&i2c_regs->CR1, I2C_CR1_ACK, enable);
}

Status_t I2C_NoiseFilterConfig(I2C_RegDef_t *i2c_regs, uint8_t digital_filter, uint8_t analog_filter_off)
{
	if (!i2c_instance_valid(i2c_regs) || (digital_filter > 0x0FU) ||
			((analog_filter_off != ENABLE) && (analog_filter_off != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	// FLTR is write-only: digital_filter in bits 3:0, ANOFF in bit 4.
	i2c_regs->FLTR = (uint32_t)(digital_filter | ((analog_filter_off != 0U ? 1U : 0U) << I2C_FLTR_ANOFF));
	return STATUS_OK;
}

Status_t I2C_AddressingMode(I2C_RegDef_t *i2c_regs, uint8_t mode)
{
	if (!i2c_instance_valid(i2c_regs) || (mode > I2C_ADDRESSING_10BIT))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&i2c_regs->OAR1, I2C_OAR1_ADDMODE, mode);
}

Status_t I2C_DMAEnable(I2C_RegDef_t *i2c_regs, uint8_t enable)
{
	if (!i2c_instance_valid(i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&i2c_regs->CR2, I2C_CR2_DMAEN, enable);
}

Status_t I2C_MasterSendData(I2C_Handle_t *i2c_handle, uint8_t *tx_buffer, uint32_t len,
						uint8_t slave_addr, uint8_t sr)
{
	Status_t ret;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs) ||
			(len == 0U) || (tx_buffer == NULL) || (slave_addr > 0x7FU) || !i2c_sr_valid(sr))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = i2c_master_addr_phase(i2c_handle, slave_addr, 0U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	i2c_clear_addr_flag(i2c_handle);
	return i2c_send_bytes(i2c_handle, tx_buffer, len, sr);
}

Status_t I2C_MasterReceiveData(I2C_Handle_t *i2c_handle, uint8_t *rx_buffer, uint32_t len,
						 uint8_t slave_addr, uint8_t sr)
{
	Status_t ret;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs) ||
			(len == 0U) || (rx_buffer == NULL) || (slave_addr > 0x7FU) || !i2c_sr_valid(sr))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = i2c_master_addr_phase(i2c_handle, slave_addr, 1U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return i2c_receive_bytes(i2c_handle, rx_buffer, len, sr);
}

Status_t I2C_MemWrite(I2C_Handle_t *i2c_handle, uint8_t slave_addr,
						uint16_t mem_address, uint8_t mem_addr_size,
						uint8_t *data, uint32_t data_len)
{
	Status_t ret;
	I2C_RegDef_t *i2c_regs;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs) ||
			(data == NULL) || (data_len == 0U) || (slave_addr > 0x7FU) ||
			((mem_addr_size != 1U) && (mem_addr_size != 2U)))
	{
		return STATUS_INVALID_PARAM;
	}

	i2c_regs = i2c_handle->i2c_regs;
	ret = i2c_master_addr_phase(i2c_handle, slave_addr, 0U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	i2c_clear_addr_flag(i2c_handle);

	if (mem_addr_size == 2U)
	{
		ret = WaitForFlagSet(&i2c_regs->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			(void)I2C_AbortMaster(i2c_handle);
			return ret;
		}
		i2c_regs->DR = (uint8_t)(mem_address >> 8);
	}

	ret = WaitForFlagSet(&i2c_regs->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		(void)I2C_AbortMaster(i2c_handle);
		return ret;
	}
	i2c_regs->DR = (uint8_t)(mem_address & 0xFFU);

	return i2c_send_bytes(i2c_handle, data, data_len, I2C_DISABLE_SR);
}

Status_t I2C_MemRead(I2C_Handle_t *i2c_handle, uint8_t slave_addr,
						uint16_t mem_address, uint8_t mem_addr_size,
						uint8_t *data, uint32_t data_len)
{
	Status_t ret;
	I2C_RegDef_t *i2c_regs;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs) ||
			(data == NULL) || (data_len == 0U) || (slave_addr > 0x7FU) ||
			((mem_addr_size != 1U) && (mem_addr_size != 2U)))
	{
		return STATUS_INVALID_PARAM;
	}

	i2c_regs = i2c_handle->i2c_regs;
	ret = i2c_master_addr_phase(i2c_handle, slave_addr, 0U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	i2c_clear_addr_flag(i2c_handle);

	if (mem_addr_size == 2U)
	{
		ret = WaitForFlagSet(&i2c_regs->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			(void)I2C_AbortMaster(i2c_handle);
			return ret;
		}
		i2c_regs->DR = (uint8_t)(mem_address >> 8);
	}

	ret = WaitForFlagSet(&i2c_regs->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		(void)I2C_AbortMaster(i2c_handle);
		return ret;
	}
	i2c_regs->DR = (uint8_t)(mem_address & 0xFFU);

	// BTF says the address byte left the peripheral before the repeated START.
	ret = WaitForFlagSet(&i2c_regs->SR1, I2C_FLAG_BTF, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		(void)I2C_AbortMaster(i2c_handle);
		return ret;
	}

	ret = i2c_master_addr_phase(i2c_handle, slave_addr, 1U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return i2c_receive_bytes(i2c_handle, data, data_len, I2C_DISABLE_SR);
}

Status_t I2C_GenerateStopCondition(I2C_RegDef_t *i2c_regs)
{
	if (!i2c_instance_valid(i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&i2c_regs->CR1, I2C_CR1_STOP, ENABLE);
}

Status_t I2C_MasterSendDataIT(I2C_Handle_t *i2c_handle, uint8_t *tx_buffer, uint32_t len,
							 uint8_t slave_addr, uint8_t sr)
{
	uint32_t primask;
	Status_t ret;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs) ||
			(tx_buffer == NULL) || (len == 0U) || (slave_addr > 0x7FU) || !i2c_sr_valid(sr))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (i2c_handle->tx_rx_state != I2C_READY)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	i2c_handle->tx_buffer = tx_buffer;
	i2c_handle->tx_len = len;
	i2c_handle->dev_addr = slave_addr;
	i2c_handle->sr = sr;
	i2c_handle->tx_rx_state = I2C_BUSY_IN_TX;

	(void)I2C_GenerateStartCondition(i2c_handle->i2c_regs);
	ret = i2c_interrupts_control(i2c_handle->i2c_regs, ENABLE);
	if (ret != STATUS_OK)
	{
		(void)I2C_AbortMaster(i2c_handle);
		i2c_handle->tx_rx_state = I2C_READY;
		i2c_handle->tx_buffer = NULL;
		i2c_handle->tx_len = 0U;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t I2C_MasterReceiveDataIT(I2C_Handle_t *i2c_handle, uint8_t *rx_buffer, uint32_t len,
								uint8_t slave_addr, uint8_t sr)
{
	uint32_t primask;
	Status_t ret;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs) ||
			(rx_buffer == NULL) || (len == 0U) || (slave_addr > 0x7FU) || !i2c_sr_valid(sr))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (i2c_handle->tx_rx_state != I2C_READY)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	i2c_handle->rx_buffer = rx_buffer;
	i2c_handle->rx_len = len;
	i2c_handle->rx_size = len;
	i2c_handle->dev_addr = slave_addr;
	i2c_handle->sr = sr;
	i2c_handle->tx_rx_state = I2C_BUSY_IN_RX;

	(void)I2C_GenerateStartCondition(i2c_handle->i2c_regs);
	ret = i2c_interrupts_control(i2c_handle->i2c_regs, ENABLE);
	if (ret != STATUS_OK)
	{
		(void)I2C_AbortMaster(i2c_handle);
		i2c_handle->tx_rx_state = I2C_READY;
		i2c_handle->rx_buffer = NULL;
		i2c_handle->rx_len = 0U;
		i2c_handle->rx_size = 0U;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t I2C_CloseSendData(I2C_Handle_t *i2c_handle)
{
	Status_t ret;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = i2c_close_transfer(i2c_handle);
	i2c_handle->tx_buffer = NULL;
	i2c_handle->tx_len = 0U;
	return ret;
}

Status_t I2C_CloseReceiveData(I2C_Handle_t *i2c_handle)
{
	Status_t ret;
	Status_t ack_ret = STATUS_OK;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = i2c_close_transfer(i2c_handle);
	i2c_handle->rx_buffer = NULL;
	i2c_handle->rx_len = 0U;
	i2c_handle->rx_size = 0U;

	if (i2c_handle->config.ack_control == I2C_ACK_ENABLE)
	{
		ack_ret = I2C_ManageAcking(i2c_handle->i2c_regs, I2C_ACK_ENABLE);
	}

	return (ret == STATUS_OK) ? ack_ret : ret;
}

Status_t I2C_SlaveSendData(I2C_RegDef_t *i2c, uint8_t data)
{
	if (!i2c_instance_valid(i2c))
	{
		return STATUS_INVALID_PARAM;
	}

	i2c->DR = data;
	return STATUS_OK;
}

uint8_t I2C_SlaveReceiveData(I2C_RegDef_t *i2c)
{
	if (!i2c_instance_valid(i2c))
	{
		return I2C_DATA_INVALID;
	}

	return (uint8_t)i2c->DR;
}

Status_t I2C_SlaveEnableDisableCallbackEvents(I2C_RegDef_t *i2c_regs, uint8_t enable)
{
	if (!i2c_instance_valid(i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return i2c_interrupts_control(i2c_regs, enable);
}

Status_t I2C_ClearFlag(I2C_RegDef_t *i2c_regs, uint32_t flag)
{
	uint32_t writable;

	if (!i2c_instance_valid(i2c_regs) || (flag == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// SB, ADDR, BTF, STOPF, RXNE and TXE clear on specific register accesses.
	writable = flag & ~(I2C_FLAG_SB | I2C_FLAG_ADDR | I2C_FLAG_BTF |
		I2C_FLAG_STOPF | I2C_FLAG_RXNE | I2C_FLAG_TXE);
	if (writable == 0U)
	{
		return STATUS_OK;
	}

	return ClearFlag(&i2c_regs->SR1, writable);
}

void I2C_EV_IRQHandling(I2C_Handle_t *i2c_handle)
{
	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs))
	{
		return;
	}

	// This handler serves master and slave mode, so every event is checked against the mode the
	// peripheral is actually in
	uint32_t temp1 = i2c_handle->i2c_regs->CR2 & (1U << I2C_CR2_ITEVTEN);
	uint32_t temp2 = i2c_handle->i2c_regs->CR2 & (1U << I2C_CR2_ITBUFEN);
	uint32_t temp3;

	temp3 = i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_SB);

	//1. SB: the START is on the wire, so the address phase runs next. SB is master only, a slave
	// never sets it
	if (temp1 && temp3)
	{
		if (i2c_handle->tx_rx_state == I2C_BUSY_IN_TX)
		{
			(void)I2C_SendAddress(i2c_handle->i2c_regs, i2c_handle->dev_addr, 0U);
		}
		else if (i2c_handle->tx_rx_state == I2C_BUSY_IN_RX)
		{
			(void)I2C_SendAddress(i2c_handle->i2c_regs, i2c_handle->dev_addr, 1U);
		}
	}

	temp3 = i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_ADDR);

	//2. ADDR: the address was sent in master mode, or matched in slave mode
	if (temp1 && temp3)
	{
		i2c_clear_addr_flag(i2c_handle);
	}

	temp3 = i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_BTF);

	//3. BTF: a byte finished in both directions. A transmit ends here rather than on TXE,
	// because only BTF says the last byte really left the peripheral
	if (temp1 && temp3)
	{
		if (i2c_handle->tx_rx_state == I2C_BUSY_IN_TX)
		{
			if (i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_TXE))
			{
				if (i2c_handle->tx_len == 0)
				{
					// Both TXE and BTF are set with nothing left to send, so the transfer is over
					if (i2c_handle->sr == I2C_DISABLE_SR)
					{
						(void)I2C_GenerateStopCondition(i2c_handle->i2c_regs);
					}

					(void)I2C_CloseSendData(i2c_handle);
					i2c_notify(i2c_handle, I2C_EV_TX_CMPLT);
				}
			}
		}
	}

	temp3 = i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_STOPF);

	//4. STOPF: a master put a STOP on the bus. Slave mode only, a master never sets it. The flag
	// is cleared by reading SR1 and then writing CR1, which is why CR1 is written back
	if (temp1 && temp3)
	{
		(void)i2c_handle->i2c_regs->SR1;
		i2c_handle->i2c_regs->CR1 = i2c_handle->i2c_regs->CR1;

		i2c_notify(i2c_handle, I2C_EV_STOP);
	}

	temp3 = i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_TXE);

	//5. TXE: DR is empty. ITBUFEN gates it, because a transmit also needs TXE at the very end,
	// when the last byte has already been handed over and nothing is left to load
	if (temp1 && temp2 && temp3)
	{
		if (i2c_handle->i2c_regs->SR2 & (1U << I2C_SR2_MSL))
		{
			if (i2c_handle->tx_rx_state == I2C_BUSY_IN_TX)
			{
				i2c_handle_txe_interrupt(i2c_handle);
			}
		}
		else
		{
			// Slave mode: TRA says this peripheral is the one transmitting, so the application
			// is asked for the next byte instead of the driver touching DR
			if (i2c_handle->i2c_regs->SR2 & (1U << I2C_SR2_TRA))
			{
				i2c_notify(i2c_handle, I2C_EV_DATA_REQ);
			}
		}
	}

	temp3 = i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_RXNE);

	//6. RXNE: DR holds a byte that was never read
	if (temp1 && temp2 && temp3)
	{
		if (i2c_handle->i2c_regs->SR2 & (1U << I2C_SR2_MSL))
		{
			if (i2c_handle->tx_rx_state == I2C_BUSY_IN_RX)
			{
				i2c_handle_rxne_interrupt(i2c_handle);
			}
		}
		else
		{
			if (!(i2c_handle->i2c_regs->SR2 & (1U << I2C_SR2_TRA)))
			{
				i2c_notify(i2c_handle, I2C_EV_DATA_RCV);
			}
		}
	}
}

void I2C_ER_IRQHandling(I2C_Handle_t *i2c_handle)
{
	uint32_t temp1;
	uint32_t temp2;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs))
	{
		return;
	}

	// Every error is reported only while ITERREN is set, which is what keeps a flag the
	// application cleared by hand from being reported twice
	temp2 = i2c_handle->i2c_regs->CR2 & (1U << I2C_CR2_ITERREN);

	//1. BERR: a START or STOP condition appeared where the protocol does not allow one
	temp1 = i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_BERR);
	if (temp1 && temp2)
	{
		// Cleared by writing 0 to it, which is the one error flag that is not read-cleared
		(void)ClearBits(&i2c_handle->i2c_regs->SR1, (1U << I2C_SR1_BERR));
		i2c_notify(i2c_handle, I2C_ERROR_BERR);
	}

	//2. ARLO: another master won the bus while this one was still addressing
	temp1 = i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_ARLO);
	if (temp1 && temp2)
	{
		(void)ClearBits(&i2c_handle->i2c_regs->SR1, (1U << I2C_SR1_ARLO));
		i2c_notify(i2c_handle, I2C_ERROR_ARLO);
	}

	//3. AF: no slave acknowledged the address or a byte. This is the error a master meets in
	// normal use, when it addresses a slave that is not on the bus
	temp1 = i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_AF);
	if (temp1 && temp2)
	{
		(void)ClearBits(&i2c_handle->i2c_regs->SR1, (1U << I2C_SR1_AF));

		// A master that was NACKed still owns the bus: hardware releases SDA on AF but generates
		// no STOP of its own, so without one the bus stays busy for every later transfer. A slave
		// does not drive SCL/SDA and must not generate a STOP (RM0390, error management)
		if (i2c_handle->i2c_regs->SR2 & (1U << I2C_SR2_MSL))
		{
			(void)I2C_GenerateStopCondition(i2c_handle->i2c_regs);
		}

		// The transfer is over as far as this master is concerned, so the handle is closed here:
		// the event interrupt never runs the rest of the byte phase after a NACK. Without this the
		// handle would stay busy and every later transfer would be refused
		if (i2c_handle->tx_rx_state == I2C_BUSY_IN_TX)
		{
			(void)I2C_CloseSendData(i2c_handle);
		}
		else if (i2c_handle->tx_rx_state == I2C_BUSY_IN_RX)
		{
			(void)I2C_CloseReceiveData(i2c_handle);
		}

		i2c_notify(i2c_handle, I2C_ERROR_AF);
	}

	//4. OVR: a byte arrived while RXNE was still set, so the previous one was lost
	temp1 = i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_OVR);
	if (temp1 && temp2)
	{
		(void)ClearBits(&i2c_handle->i2c_regs->SR1, (1U << I2C_SR1_OVR));
		i2c_notify(i2c_handle, I2C_ERROR_OVR);
	}

	//5. TIMEOUT: SCL was held low for 25 ms, which means the slave is stuck
	temp1 = i2c_handle->i2c_regs->SR1 & (1U << I2C_SR1_TIMEOUT);
	if (temp1 && temp2)
	{
		(void)ClearBits(&i2c_handle->i2c_regs->SR1, (1U << I2C_SR1_TIMEOUT));
		i2c_notify(i2c_handle, I2C_ERROR_TIMEOUT);
	}
}

__weak void I2C_ApplicationEventCallback(I2C_Handle_t *i2c_handle, uint8_t event)
{
	// The weak default body: the application overrides this function to receive the events. Both
	// parameters are unused here, so they are discarded to keep -Wunused-parameter clean
	(void)i2c_handle;
	(void)event;
}

Status_t I2C_RegisterEventCallback(I2C_Handle_t *i2c_handle, I2C_EventCallback_t callback,
	void *user_context)
{
	uint32_t primask;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	i2c_handle->event_callback = callback;
	i2c_handle->user_context = (callback != NULL) ? user_context : NULL;
	Driver_ExitCriticalSection(primask);
	return STATUS_OK;
}

uint8_t I2C_IsBusBusy(I2C_RegDef_t *i2c_regs)
{
	if (!i2c_instance_valid(i2c_regs))
	{
		return (uint8_t)FLAG_RESET;
	}

	if ((i2c_regs->SR2 & (1U << I2C_SR2_BUSY)) != 0U)
	{
		return (uint8_t)FLAG_SET;
	}

	return (uint8_t)FLAG_RESET;
}

uint8_t I2C_GetFlagStatus(I2C_RegDef_t *i2c_regs, uint32_t flag)
{
	if (!i2c_instance_valid(i2c_regs) || (flag == 0U))
	{
		return (uint8_t)FLAG_RESET;
	}

	return GetFlagStatus(&i2c_regs->SR1, flag);
}

Status_t I2C_GenerateStartCondition(I2C_RegDef_t *i2c_regs)
{
	if (!i2c_instance_valid(i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&i2c_regs->CR1, I2C_CR1_START, ENABLE);
}

Status_t I2C_ClearAddrFlag(I2C_RegDef_t *i2c_regs)
{
	if (!i2c_instance_valid(i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	// ADDR clears only after SR1 is read followed by SR2.
	(void)i2c_regs->SR1;
	(void)i2c_regs->SR2;
	return STATUS_OK;
}

Status_t I2C_TryWriteByte(I2C_RegDef_t *i2c_regs, uint8_t data)
{
	if (!i2c_instance_valid(i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	if (I2C_GetFlagStatus(i2c_regs, I2C_FLAG_TXE) != (uint8_t)FLAG_SET)
	{
		return STATUS_BUSY;
	}

	i2c_regs->DR = data;
	return STATUS_OK;
}

Status_t I2C_SendAddress(I2C_RegDef_t *i2c_regs, uint8_t slave_addr, uint8_t is_read)
{
	if (!i2c_instance_valid(i2c_regs) || (slave_addr > 0x7FU) || (is_read > 1U))
	{
		return STATUS_INVALID_PARAM;
	}

	i2c_regs->DR = (uint8_t)(((uint32_t)slave_addr << 1U) | (uint32_t)is_read);
	return STATUS_OK;
}

Status_t I2C_TryReadByte(I2C_RegDef_t *i2c_regs, uint8_t *data)
{
	uint32_t sr1;
	uint32_t error_mask;
	uint8_t value;

	if (!i2c_instance_valid(i2c_regs) || (data == NULL))
	{
		return STATUS_INVALID_PARAM;
	}

	sr1 = i2c_regs->SR1;
	if ((sr1 & I2C_FLAG_RXNE) == 0U)
	{
		return STATUS_BUSY;
	}

	value = (uint8_t)i2c_regs->DR;
	error_mask = I2C_FLAG_BERR | I2C_FLAG_ARLO | I2C_FLAG_AF |
		I2C_FLAG_OVR | I2C_FLAG_TIMEOUT;
	if ((sr1 & error_mask) != 0U)
	{
		return STATUS_ERROR;
	}

	*data = value;
	return STATUS_OK;
}

Status_t I2C_AbortMaster(I2C_Handle_t *i2c_handle)
{
	I2C_RegDef_t *i2c_regs;
	uint32_t error_mask;
	Status_t result = STATUS_OK;
	Status_t ret;

	if ((i2c_handle == NULL) || !i2c_instance_valid(i2c_handle->i2c_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	i2c_regs = i2c_handle->i2c_regs;
	error_mask = I2C_FLAG_BERR | I2C_FLAG_ARLO | I2C_FLAG_AF |
		I2C_FLAG_OVR | I2C_FLAG_TIMEOUT;
	ret = I2C_ClearFlag(i2c_regs, error_mask);
	if ((ret != STATUS_OK) && (result == STATUS_OK))
	{
		result = ret;
	}

	if ((i2c_regs->SR2 & (1U << I2C_SR2_MSL)) != 0U)
	{
		ret = I2C_GenerateStopCondition(i2c_regs);
		if ((ret != STATUS_OK) && (result == STATUS_OK))
		{
			result = ret;
		}
	}

	if (i2c_handle->config.ack_control == I2C_ACK_ENABLE)
	{
		ret = I2C_ManageAcking(i2c_regs, I2C_ACK_ENABLE);
		if ((ret != STATUS_OK) && (result == STATUS_OK))
		{
			result = ret;
		}
	}

	return result;
}

/* @brief Waits for ADDR while detecting an address NACK (AF). */
static Status_t i2c_wait_addr(I2C_Handle_t *i2c_handle)
{
	uint32_t timeout = I2C_TIMEOUT_LOOPS;
	I2C_RegDef_t *i2c_regs = i2c_handle->i2c_regs;

	while (timeout > 0U)
	{
		uint32_t sr1 = i2c_regs->SR1;

		if ((sr1 & I2C_FLAG_ADDR) != 0U)
		{
			return STATUS_OK;
		}

		if ((sr1 & I2C_FLAG_AF) != 0U)
		{
			(void)ClearBits(&i2c_regs->SR1, (1U << I2C_SR1_AF));
			if ((i2c_regs->SR2 & (1U << I2C_SR2_MSL)) != 0U)
			{
				(void)PeripheralEnable(&i2c_regs->CR1, I2C_CR1_STOP, ENABLE);
			}
			return STATUS_ERROR;
		}

		timeout--;
	}

	(void)I2C_AbortMaster(i2c_handle);
	return STATUS_TIMEOUT;
}

/* @brief Runs START and the address phase: SB, address byte, ADDR/AF, all bounded. */
static Status_t i2c_master_addr_phase(I2C_Handle_t *i2c_handle, uint8_t slave_addr, uint8_t is_read)
{
	Status_t ret;

	(void)I2C_GenerateStartCondition(i2c_handle->i2c_regs);

	ret = WaitForFlagSet(&i2c_handle->i2c_regs->SR1, I2C_FLAG_SB, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		(void)I2C_AbortMaster(i2c_handle);
		return ret;
	}

	if (is_read != 0U)
	{
		(void)I2C_SendAddress(i2c_handle->i2c_regs, slave_addr, 1U);
	}
	else
	{
		(void)I2C_SendAddress(i2c_handle->i2c_regs, slave_addr, 0U);
	}

	return i2c_wait_addr(i2c_handle);
}

/* @brief Writes len bytes to DR, waits out the last frame, and releases the bus per sr. */
static Status_t i2c_send_bytes(I2C_Handle_t *i2c_handle, uint8_t *buffer, uint32_t len, uint8_t sr)
{
	Status_t ret;

	while (len > 0U)
	{
		ret = WaitForFlagSet(&i2c_handle->i2c_regs->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			(void)I2C_AbortMaster(i2c_handle);
			return ret;
		}

		i2c_handle->i2c_regs->DR = *buffer;
		buffer++;
		len--;
	}

	ret = WaitForFlagSet(&i2c_handle->i2c_regs->SR1, I2C_FLAG_TXE, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		(void)I2C_AbortMaster(i2c_handle);
		return ret;
	}

	ret = WaitForFlagSet(&i2c_handle->i2c_regs->SR1, I2C_FLAG_BTF, I2C_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		(void)I2C_AbortMaster(i2c_handle);
		return ret;
	}

	if ((sr == I2C_DISABLE_SR) && (I2C_GenerateStopCondition(i2c_handle->i2c_regs) != STATUS_OK))
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

/* @brief Reads len bytes from DR with NACK/STOP on the last one, then restores ACK. */
static Status_t i2c_receive_bytes(I2C_Handle_t *i2c_handle, uint8_t *buffer, uint32_t len, uint8_t sr)
{
	uint32_t i;
	Status_t ret = STATUS_OK;

	if (len == 1U)
	{
		(void)I2C_ManageAcking(i2c_handle->i2c_regs, I2C_ACK_DISABLE);
		i2c_clear_addr_flag(i2c_handle);

		ret = WaitForFlagSet(&i2c_handle->i2c_regs->SR1, I2C_FLAG_RXNE, I2C_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			(void)I2C_AbortMaster(i2c_handle);
			return ret;
		}

		if ((sr == I2C_DISABLE_SR) &&
				(I2C_GenerateStopCondition(i2c_handle->i2c_regs) != STATUS_OK))
		{
			(void)I2C_AbortMaster(i2c_handle);
			return STATUS_ERROR;
		}

		*buffer = (uint8_t)i2c_handle->i2c_regs->DR;
	}
	else
	{
		i2c_clear_addr_flag(i2c_handle);

		for (i = len; i > 0U; i--)
		{
			ret = WaitForFlagSet(&i2c_handle->i2c_regs->SR1, I2C_FLAG_RXNE, I2C_TIMEOUT_LOOPS);
			if (ret != STATUS_OK)
			{
				(void)I2C_AbortMaster(i2c_handle);
				return ret;
			}

			if (i == 2U)
			{
				(void)I2C_ManageAcking(i2c_handle->i2c_regs, I2C_ACK_DISABLE);
				if ((sr == I2C_DISABLE_SR) &&
						(I2C_GenerateStopCondition(i2c_handle->i2c_regs) != STATUS_OK))
				{
					(void)I2C_AbortMaster(i2c_handle);
					return STATUS_ERROR;
				}
			}

			*buffer = (uint8_t)i2c_handle->i2c_regs->DR;
			buffer++;
		}
	}

	if (i2c_handle->config.ack_control == I2C_ACK_ENABLE)
	{
		if (I2C_ManageAcking(i2c_handle->i2c_regs, I2C_ACK_ENABLE) != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}

	return STATUS_OK;
}

/* @brief Clears ADDR with the read SR1 then read SR2 sequence the RM requires. */
static void i2c_clear_addr_flag(I2C_Handle_t *i2c_handle)
{
	if ((i2c_handle->i2c_regs->SR2 & (1U << I2C_SR2_MSL)) &&
		(i2c_handle->tx_rx_state == I2C_BUSY_IN_RX) && (i2c_handle->rx_size == 1U))
	{
		(void)I2C_ManageAcking(i2c_handle->i2c_regs, I2C_ACK_DISABLE);
	}

	(void)I2C_ClearAddrFlag(i2c_handle->i2c_regs);
}

/* @brief Moves one byte from the TX buffer to DR during an interrupt transmit. */
static void i2c_handle_txe_interrupt(I2C_Handle_t *i2c_handle)
{
	if (i2c_handle->tx_len > 0U)
	{
		i2c_handle->i2c_regs->DR = *i2c_handle->tx_buffer;
		i2c_handle->tx_len--;
		i2c_handle->tx_buffer++;
	}
}

/* @brief Reads one byte from DR into the RX buffer during an interrupt receive. */
static void i2c_handle_rxne_interrupt(I2C_Handle_t *i2c_handle)
{
	if (i2c_handle->rx_size == 1U)
	{
		*i2c_handle->rx_buffer = (uint8_t)i2c_handle->i2c_regs->DR;
		i2c_handle->rx_len--;
	}

	if (i2c_handle->rx_size > 1U)
	{
		if (i2c_handle->rx_len == 2U)
		{
			(void)I2C_ManageAcking(i2c_handle->i2c_regs, I2C_ACK_DISABLE);
		}

		*i2c_handle->rx_buffer = (uint8_t)i2c_handle->i2c_regs->DR;
		i2c_handle->rx_buffer++;
		i2c_handle->rx_len--;
	}

	if (i2c_handle->rx_len == 0U)
	{
		if (i2c_handle->sr == I2C_DISABLE_SR)
		{
			(void)I2C_GenerateStopCondition(i2c_handle->i2c_regs);
		}

		(void)I2C_CloseReceiveData(i2c_handle);
		i2c_notify(i2c_handle, I2C_EV_RX_CMPLT);
	}
}

/* @brief Stops an interrupt transfer and sets the state idle under a critical section. */
static Status_t i2c_close_transfer(I2C_Handle_t *i2c_handle)
{
	uint32_t primask;
	Status_t ret;

	primask = Driver_EnterCriticalSection();
	ret = i2c_interrupts_control(i2c_handle->i2c_regs, DISABLE);
	i2c_handle->tx_rx_state = I2C_READY;
	Driver_ExitCriticalSection(primask);

	return ret;
}

/* @brief Arms or drops the event, buffer and error interrupts as a group. */
static Status_t i2c_interrupts_control(I2C_RegDef_t *i2c_regs, uint8_t enable)
{
	return PeripheralControlMask(&i2c_regs->CR2, (1U << I2C_CR2_ITEVTEN) | (1U << I2C_CR2_ITBUFEN) |
		(1U << I2C_CR2_ITERREN), enable);
}

/* @brief Reports whether i2c_regs names one of I2C1..I2C3. */
static bool i2c_instance_valid(const I2C_RegDef_t *i2c_regs)
{
	uint32_t i;

	if (i2c_regs == NULL)
	{
		return false;
	}

	for (i = 0U; i < (sizeof(sI2cClockTable) / sizeof(sI2cClockTable[0])); i++)
	{
		if (i2c_regs == (const I2C_RegDef_t *)sI2cClockTable[i].peripheral)
		{
			return true;
		}
	}

	return false;
}

/* @brief True when sr is one of the two repeated-start selector values. */
static bool i2c_sr_valid(uint8_t sr)
{
	return (sr == I2C_DISABLE_SR) || (sr == I2C_ENABLE_SR);
}

/* @brief Dispatches an event to the registered callback or the weak fallback. */
static void i2c_notify(I2C_Handle_t *i2c_handle, uint8_t event)
{
	if (i2c_handle->event_callback != NULL)
	{
		i2c_handle->event_callback(i2c_handle->user_context, i2c_handle, event);
	}
	else
	{
		I2C_ApplicationEventCallback(i2c_handle, event);
	}
}
