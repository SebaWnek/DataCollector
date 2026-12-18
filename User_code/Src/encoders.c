/*
 * encoders.c
 *
 *  Created on: 5 gru 2026
 *      Author: sebaw
 */

#include "encoders.h"
#include "main.h"
#include "fdcan.h"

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

static uint8_t mux_select_error_logged[TCA9548_CHANNEL_COUNT];
static uint8_t encoder_read_error_logged[ENCODER_COUNT];
static uint8_t encoder_debug_read_error_logged[ENCODER_COUNT];

#define AS5600_CONF_REG 0x07 // Configuration register of the AS5600 encoder

#define AS5600_CONF_1 0b00000110 // Configuration for the AS5600 encoder: Watchdog disabled, slow filter at 4x, fast filter at 6LSB
#define AS5600_CONF_2 0b00000000 // Power mode normal, hysteresis off, output stage analog

#define AS5600_RAW_ANGLE_REG 0x0C // Register for reading the raw angle value from the AS5600 encoder
#define AS5600_ANGLE_REG 0x0E // Register for reading the angle value from the AS5600 encoder

#define AS5600_STATUS_REG 0x0B // Register for reading the status of the AS5600 encoder

encoder_buffer_t encoder_buffer;

static HAL_StatusTypeDef select_encoder(uint8_t mux_channel);
static HAL_StatusTypeDef encoder_init(uint8_t axis);
static void encoder_check_status(uint8_t axis, uint8_t mux_channel);
static void log_i2c_error(G4_I2C_Operation operation, uint8_t axis,
		uint8_t mux_channel, HAL_StatusTypeDef status);

static HAL_StatusTypeDef select_encoder(uint8_t mux_channel)
{
	if (mux_channel >= TCA9548_CHANNEL_COUNT)
	{
		DEBUG_PRINTF("Invalid TCA9548A channel: %u\n", (unsigned int)mux_channel);
		write_error_message("Invalid TCA9548A channel: %u\n", (unsigned int)mux_channel);
		log_g4_invalid_mux_channel_t log_data = {.channel = mux_channel};
		write_blackbox_log(LOG_LEVEL_ERROR, LOG_TYPE_G4_INVALID_MUX_CHANNEL,
				&log_data, sizeof(log_data));
		return HAL_ERROR;
	}
	uint8_t channel_mask = (uint8_t)(1U << mux_channel);

	HAL_StatusTypeDef status = HAL_I2C_Master_Transmit(
			&hi2c1, TCA9548_ADDRESS << 1, &channel_mask, 1, I2C_TIMEOUT_MS);
	if (status != HAL_OK)
	{
		DEBUG_PRINTF("I2C mux ch%u select failed: %d/0x%08lX\n",
				(unsigned int)mux_channel, status, (unsigned long)HAL_I2C_GetError(&hi2c1));
		if (mux_select_error_logged[mux_channel] == 0U)
		{
			write_error_message("I2C mux ch%u select failed: %d/0x%08lX\n",
					(unsigned int)mux_channel,
					status, (unsigned long)HAL_I2C_GetError(&hi2c1));
			log_i2c_error(G4_I2C_OPERATION_MUX_SELECT, 0U, mux_channel, status);
			mux_select_error_logged[mux_channel] = 1U;
		}
	}
	else
	{
		mux_select_error_logged[mux_channel] = 0U;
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
		write_info_message("Encoder %d initialized\n", axis);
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
		DEBUG_PRINTF("Encoder %u init fail: %d/0x%08lX\n",
				(unsigned int)axis, status, (unsigned long)HAL_I2C_GetError(&hi2c1));
		write_error_message("Encoder %u init fail: %d/0x%08lX\n",
				(unsigned int)axis,
				status, (unsigned long)HAL_I2C_GetError(&hi2c1));
		log_i2c_error(G4_I2C_OPERATION_ENCODER_INIT, axis,
				encoder_mux_channels[axis - 1U], status);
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
		uint8_t axis = (uint8_t)(encoder_index + 1U);
		DEBUG_PRINTF("Checking status of encoder %u\n", (unsigned int)axis);
		write_info_message("Checking status of encoder %u\n", (unsigned int)axis);
		encoder_check_status(axis, encoder_mux_channels[encoder_index]);
	}
}

static void encoder_check_status(uint8_t axis, uint8_t mux_channel)
{
	uint8_t status = 0U;
	HAL_StatusTypeDef read_status = HAL_I2C_Mem_Read(&hi2c1, AS5600_ADDRESS << 1,
			AS5600_STATUS_REG, I2C_MEMADD_SIZE_8BIT, &status, 1, HAL_MAX_DELAY);
	if (read_status != HAL_OK)
	{
		DEBUG_PRINTF("Encoder %u status read fail: 0x%08lX\n",
				(unsigned int)axis, (unsigned long)HAL_I2C_GetError(&hi2c1));
		write_error_message("Encoder %u status read fail: 0x%08lX\n",
				(unsigned int)axis, (unsigned long)HAL_I2C_GetError(&hi2c1));
		log_i2c_error(G4_I2C_OPERATION_ENCODER_STATUS_READ, axis, mux_channel, read_status);
		return;
	}

	uint8_t magnet_status_error = 0U;
	if (status & 0x20)
	{
		DEBUG_PRINTF("Magnet detected\n");
		write_info_message("Magnet detected\n");
	}
	else
	{
		DEBUG_PRINTF("Encoder %u magnet not detected\n", (unsigned int)axis);
		write_error_message("Encoder %u magnet not detected\n", (unsigned int)axis);
		magnet_status_error = 1U;
	}
	if (status & 0x10)
	{
		DEBUG_PRINTF("Encoder %u magnet too weak\n", (unsigned int)axis);
		write_error_message("Encoder %u magnet too weak\n", (unsigned int)axis);
		magnet_status_error = 1U;
	}
	else if(status & 0x08)
	{
		DEBUG_PRINTF("Encoder %u magnet too strong\n", (unsigned int)axis);
		write_error_message("Encoder %u magnet too strong\n", (unsigned int)axis);
		magnet_status_error = 1U;
	}
	else if (status & 0x20)
	{
		DEBUG_PRINTF("Magnet strength OK\n");
		write_info_message("Magnet strength OK\n");
	}
	if (magnet_status_error != 0U)
	{
		log_g4_encoder_magnet_status_t log_data = {
				.axis = axis,
				.status = status
		};
		write_blackbox_log(LOG_LEVEL_ERROR, LOG_TYPE_G4_ENCODER_MAGNET_STATUS,
				&log_data, sizeof(log_data));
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
		HAL_StatusTypeDef read_status = HAL_I2C_Mem_Read(&hi2c1, AS5600_ADDRESS << 1,
				AS5600_RAW_ANGLE_REG, I2C_MEMADD_SIZE_8BIT, angle_data, 2, HAL_MAX_DELAY);
		if (read_status != HAL_OK)
		{
			uint8_t axis = (uint8_t)(encoder_index + 1U);
			DEBUG_PRINTF("Encoder %u debug read fail: 0x%08lX\n",
					(unsigned int)axis, (unsigned long)HAL_I2C_GetError(&hi2c1));
			if (encoder_debug_read_error_logged[encoder_index] == 0U)
			{
				write_error_message("Encoder %u debug read fail: 0x%08lX\n",
						(unsigned int)axis, (unsigned long)HAL_I2C_GetError(&hi2c1));
				log_i2c_error(G4_I2C_OPERATION_ENCODER_DEBUG_READ, axis,
						encoder_mux_channels[encoder_index], read_status);
				encoder_debug_read_error_logged[encoder_index] = 1U;
			}
			return;
		}
		encoder_debug_read_error_logged[encoder_index] = 0U;
		angle = (angle_data[0] << 8) | angle_data[1];
		DEBUG_PRINTF("Encoder %u angle: %u\n",
				(unsigned int)(encoder_index + 1U), (unsigned int)angle);
		write_info_message("Encoder %u angle: %u\n",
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
		HAL_StatusTypeDef read_status = HAL_I2C_Mem_Read(&hi2c1, AS5600_ADDRESS << 1,
				AS5600_ANGLE_REG, I2C_MEMADD_SIZE_8BIT, angle_data, 2, HAL_MAX_DELAY);
		if (read_status != HAL_OK)
		{
			uint8_t axis = (uint8_t)(encoder_index + 1U);
			DEBUG_PRINTF("Encoder %u angle read fail: 0x%08lX\n",
					(unsigned int)axis, (unsigned long)HAL_I2C_GetError(&hi2c1));
			if (encoder_read_error_logged[encoder_index] == 0U)
			{
				write_error_message("Encoder %u angle read fail: 0x%08lX\n",
						(unsigned int)axis, (unsigned long)HAL_I2C_GetError(&hi2c1));
				log_i2c_error(G4_I2C_OPERATION_ENCODER_ANGLE_READ, axis,
						encoder_mux_channels[encoder_index], read_status);
				encoder_read_error_logged[encoder_index] = 1U;
			}
			return;
		}
		encoder_read_error_logged[encoder_index] = 0U;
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

static void log_i2c_error(G4_I2C_Operation operation, uint8_t axis,
		uint8_t mux_channel, HAL_StatusTypeDef status)
{
	log_g4_i2c_error_t log_data = {
			.operation = (uint8_t)operation,
			.axis = axis,
			.mux_channel = mux_channel,
			.hal_status = (uint8_t)status,
			.hal_error = HAL_I2C_GetError(&hi2c1)
	};
	write_blackbox_log(LOG_LEVEL_ERROR, LOG_TYPE_G4_I2C_ERROR,
			&log_data, sizeof(log_data));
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
