/*
 * encoders.c
 *
 *  Created on: 5 gru 2026
 *      Author: sebaw
 */

#include "encoders.h"
#include "main.h"
#include "debug_printf.h"

#define TCA9548_ADDRESS 0x70 // I2C address of the TCA9548A multiplexer
#define AS5600_ADDRESS 0x36 // I2C address of the AS5600 encoder

#define AXIS_COUNT 5 // Number of axes

#define AXIS_1_ADDRESS 0b00001000 // TCA9548A channel for axis 1
#define AXIS_2_ADDRESS 0b00010000 // TCA9548A channel for axis 2
#define AXIS_3_ADDRESS 0b00100000 // TCA9548A channel for axis 3
#define AXIS_4_ADDRESS 0b01000000 // TCA9548A channel for axis 4
#define AXIS_5_ADDRESS 0b10000000 // TCA9548A channel for axis 5

#define AS5600_CONF_REG 0x07 // Configuration register of the AS5600 encoder

#define AS5600_RAW_ANGLE_REG 0x0C // Register for reading the raw angle value from the AS5600 encoder
#define AS5600_ANGLE_REG 0x0E // Register for reading the angle value from the AS5600 encoder

#define AS5600_STATUS_REG 0x0B // Register for reading the status of the AS5600 encoder

void select_encoder(uint8_t axis);
void encoder_init(void);
void encoder_check_status(void);

void select_encoder(uint8_t axis)
{
	uint8_t channel;
	switch (axis) {
		case AXIS_1_ENCODER:
			channel = AXIS_1_ADDRESS;
			break;
		case AXIS_2_ENCODER:
			channel = AXIS_2_ADDRESS;
			break;
		case AXIS_3_ENCODER:
			channel = AXIS_3_ADDRESS;
			break;
		case AXIS_4_ENCODER:
			channel = AXIS_4_ADDRESS;
			break;
		case AXIS_5_ENCODER:
			channel = AXIS_5_ADDRESS;
			break;
		default:
			return; // Invalid axis
	}
	HAL_I2C_Master_Transmit(&hi2c1, TCA9548_ADDRESS << 1, &channel, 1, HAL_MAX_DELAY);
}

void encoder_init_all(void)
{
	for(uint8_t axis = AXIS_1_ENCODER; axis <= AXIS_5_ENCODER; axis++)
	{
		select_encoder(axis);
		encoder_init();
		DEBUG_PRINTF("Encoder %d initialized\n", axis);
	}
}

void encoder_init(void)
{
	/*
	 * Watchdog disabled, slow filter at fast, fast filter at 6LSB
	 * Power mode normal, hysteresis off, output stage analog
	 * page 19 of datasheet
	 */
	uint8_t config_data[2] = {0b00000111, 0b00000000};
	HAL_I2C_Mem_Write(&hi2c1, AS5600_ADDRESS << 1, AS5600_CONF_REG, I2C_MEMADD_SIZE_8BIT, config_data, 2, HAL_MAX_DELAY);
}

void encoder_check_status_all(void)
{
	for(uint8_t axis = AXIS_1_ENCODER; axis <= AXIS_5_ENCODER; axis++)
	{
		select_encoder(axis);
		DEBUG_PRINTF("Checking status of encoder %d\n", axis);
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
	for(uint8_t axis = AXIS_1_ENCODER; axis <= AXIS_5_ENCODER; axis++)
	{
		select_encoder(axis);
		HAL_I2C_Mem_Read(&hi2c1, AS5600_ADDRESS << 1, AS5600_ANGLE_REG, I2C_MEMADD_SIZE_8BIT, angle_data, 2, HAL_MAX_DELAY);
		angle = (angle_data[0] << 8) | angle_data[1];
		DEBUG_PRINTF("Encoder %d angle: %d\n", axis, angle);
	}
}
