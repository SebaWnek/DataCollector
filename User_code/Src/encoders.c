/*
 * encoders.c
 *
 *  Created on: 5 gru 2026
 *      Author: sebaw
 */

#include "encoders.h"
#include "main.h"
#include "debug_printf.h"

#define TCA9548_ADDRESS 0x70U
#define TCA9548_CHANNEL_COUNT 8U
#define AS5600_ADDRESS 0x36 // I2C address of the AS5600 encoder
#define I2C_TIMEOUT_MS 100U

static const uint8_t encoder_mux_channels[ENCODER_COUNT] = {
		AXIS_1_MUX_CHANNEL,
		AXIS_2_MUX_CHANNEL,
		AXIS_3_MUX_CHANNEL,
		AXIS_4_MUX_CHANNEL,
		AXIS_5_MUX_CHANNEL
};

#define AS5600_CONF_REG 0x07 // Configuration register of the AS5600 encoder

#define AS5600_CONF_1 0b00000110 // Configuration for the AS5600 encoder: Watchdog disabled, slow filter at 4x, fast filter at 6LSB
#define AS5600_CONF_2 0b00000000 // Power mode normal, hysteresis off, output stage analog

#define AS5600_RAW_ANGLE_REG 0x0C // Register for reading the raw angle value from the AS5600 encoder
#define AS5600_ANGLE_REG 0x0E // Register for reading the angle value from the AS5600 encoder

#define AS5600_STATUS_REG 0x0B // Register for reading the status of the AS5600 encoder

encoder_buffer_t encoder_buffer;

static HAL_StatusTypeDef select_encoder(uint8_t mux_channel);
static HAL_StatusTypeDef encoder_init(uint8_t axis);
static void encoder_check_status(void);

static HAL_StatusTypeDef select_encoder(uint8_t mux_channel)
{
	if (mux_channel >= TCA9548_CHANNEL_COUNT)
	{
		DEBUG_PRINTF("Invalid TCA9548A channel: %u\n", (unsigned int)mux_channel);
		return HAL_ERROR;
	}
	uint8_t channel_mask = (uint8_t)(1U << mux_channel);

	HAL_StatusTypeDef status = HAL_I2C_Master_Transmit(
			&hi2c1, TCA9548_ADDRESS << 1, &channel_mask, 1, I2C_TIMEOUT_MS);
	if (status != HAL_OK)
	{
		DEBUG_PRINTF("I2C mux select failed (channel %u, address 0x%02X): "
				"status %d, error 0x%08lX\n",
				(unsigned int)mux_channel, (unsigned int)TCA9548_ADDRESS,
				status, (unsigned long)HAL_I2C_GetError(&hi2c1));
	}
	return status;
}

void encoder_init_all(void)
{
	for(uint8_t encoder_index = 0; encoder_index < ENCODER_COUNT; encoder_index++)
	{
		uint8_t axis = (uint8_t)(encoder_index + 1U);
		if (select_encoder(encoder_mux_channels[encoder_index]) != HAL_OK)
		{
			return;
		}
		if (encoder_init(axis) != HAL_OK)
		{
			return;
		}
		DEBUG_PRINTF("Encoder %d initialized\n", axis);
	}
}

static HAL_StatusTypeDef encoder_init(uint8_t axis)
{
	/*
	 * Watchdog disabled, slow filter at fast, fast filter at 6LSB
	 * Power mode normal, hysteresis off, output stage analog
	 * page 19 of datasheet
	 */
	uint8_t config_data[2] = {AS5600_CONF_1, AS5600_CONF_2};
	HAL_StatusTypeDef status = HAL_I2C_Mem_Write(
			&hi2c1, AS5600_ADDRESS << 1, AS5600_CONF_REG,
			I2C_MEMADD_SIZE_8BIT, config_data, 2, I2C_TIMEOUT_MS);
	if (status != HAL_OK)
	{
		DEBUG_PRINTF("I2C encoder init failed (axis %u, address 0x%02X): "
				"status %d, error 0x%08lX\n",
				(unsigned int)axis, (unsigned int)AS5600_ADDRESS,
				status, (unsigned long)HAL_I2C_GetError(&hi2c1));
	}
	return status;
}

void encoder_check_status_all(void)
{
	for(uint8_t encoder_index = 0; encoder_index < ENCODER_COUNT; encoder_index++)
	{
		if (select_encoder(encoder_mux_channels[encoder_index]) != HAL_OK)
		{
			return;
		}
		DEBUG_PRINTF("Checking status of encoder %u\n", (unsigned int)(encoder_index + 1U));
		encoder_check_status();
	}
}

void encoder_check_status(void)
{
	uint8_t status;
	HAL_I2C_Mem_Read(&hi2c1, AS5600_ADDRESS << 1, AS5600_STATUS_REG, I2C_MEMADD_SIZE_8BIT, &status, 1, HAL_MAX_DELAY);
	if (status & 0x20)
	{
		DEBUG_PRINTF("Magnet detected\n");
	}
	else if(!(status & 0x20))
	{
		DEBUG_PRINTF("Magnet not detected\n");
	}
	if (status & 0x10)
	{
		DEBUG_PRINTF("Magnet too weak\n");
	}
	else if(status & 0x08)
	{
		DEBUG_PRINTF("Magnet too strong\n");
	}
	else
	{
		DEBUG_PRINTF("Magnet strength OK\n");
	}
}

void encoder_read_angle_debug(void)
{
	uint8_t angle_data[2];
	uint16_t angle;
	for(uint8_t encoder_index = 0; encoder_index < ENCODER_COUNT; encoder_index++)
	{
		if (select_encoder(encoder_mux_channels[encoder_index]) != HAL_OK)
		{
			return;
		}
		HAL_I2C_Mem_Read(&hi2c1, AS5600_ADDRESS << 1, AS5600_RAW_ANGLE_REG, I2C_MEMADD_SIZE_8BIT, angle_data, 2, HAL_MAX_DELAY);
		angle = (angle_data[0] << 8) | angle_data[1];
		DEBUG_PRINTF("Encoder %u angle: %u\n",
				(unsigned int)(encoder_index + 1U), (unsigned int)angle);
	}
}

void encoder_read_angle_all(void)
{
	uint8_t angle_data[2];
	for(uint8_t encoder_index = 0; encoder_index < ENCODER_COUNT; encoder_index++)
	{
		if (select_encoder(encoder_mux_channels[encoder_index]) != HAL_OK)
		{
			return;
		}
		if(HAL_I2C_Mem_Read(&hi2c1, AS5600_ADDRESS << 1, AS5600_ANGLE_REG, I2C_MEMADD_SIZE_8BIT, angle_data, 2, HAL_MAX_DELAY) != HAL_OK)
		{
			DEBUG_PRINTF("I2C encoder read failed (axis %u, address 0x%02X): "
					"error 0x%08lX\n",
					(unsigned int)(encoder_index + 1U), (unsigned int)AS5600_ADDRESS,
					(unsigned long)HAL_I2C_GetError(&hi2c1));
			return;
		}
		if (encoder_buffer.ready_memory == 1)
		{
			encoder_buffer.memory_0[encoder_index] = (angle_data[0] << 8) | angle_data[1];
		}
		else
		{
			encoder_buffer.memory_1[encoder_index] = (angle_data[0] << 8) | angle_data[1];
		}
	}
	if(encoder_buffer.ready_memory == 1)
	{
		encoder_buffer.ready_memory = 0;
	}
	else
	{
		encoder_buffer.ready_memory = 1;
	}
}


uint8_t *encoder_get_buffer_pointer(void)
{
	if(encoder_buffer.ready_memory == 0)
	{
		return (uint8_t *)&encoder_buffer.memory_0;
	}
	else
	{
		return (uint8_t *)&encoder_buffer.memory_1;
	}
}
