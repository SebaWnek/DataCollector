#include "fdcan.h"
#include "string.h"
#include "encoders.h"
#include <stdarg.h>
#include <stdio.h>

#define ENCODER_DATA_LENGTH 10 // 2 bytes for each encoder angle (5 encoders)

FDCAN_TxHeaderTypeDef   TxHeader;
FDCAN_RxHeaderTypeDef   RxHeader;
uint8_t               	TxData[64];
uint8_t               	RxData[64];
static uint8_t unknown_message_logged;
static uint32_t last_unknown_message_id;

static void transmit_message(uint32_t identifier, uint32_t data_length, const uint8_t *data);
static void write_formatted_message(uint32_t identifier, const char *format, va_list args);

void fdcan_init()
{
	TxHeader.Identifier = 0x0;
	TxHeader.IdType = FDCAN_STANDARD_ID;
	TxHeader.TxFrameType = FDCAN_DATA_FRAME;
	TxHeader.DataLength = FDCAN_DLC_BYTES_12;
	TxHeader.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
	TxHeader.BitRateSwitch = FDCAN_BRS_ON;
	TxHeader.FDFormat = FDCAN_FD_CAN;
	TxHeader.TxEventFifoControl = FDCAN_NO_TX_EVENTS;
	TxHeader.MessageMarker = 0;

	if(HAL_FDCAN_Start(&hfdcan2)!= HAL_OK)
	{
		Error_Handler();
	}
	if (HAL_FDCAN_ActivateNotification(&hfdcan2, FDCAN_IT_RX_FIFO0_NEW_MESSAGE, 0) != HAL_OK)
	{
		/* Notification Error */
		Error_Handler();
	}
}

void transmit_error_message(uint8_t *error_data, uint8_t error_data_length)
{
	uint8_t message[64] = {0};
	if ((error_data == NULL) || (error_data_length > sizeof(message)))
	{
		Error_Handler();
		return;
	}
	memcpy(message, error_data, error_data_length);
	transmit_message(ERROR_MESSAGE_ID, FDCAN_DLC_BYTES_64, message);
}

void transmit_info_message(uint8_t *info_data, uint8_t info_data_length)
{
	uint8_t message[64] = {0};
	if ((info_data == NULL) || (info_data_length > sizeof(message)))
	{
		Error_Handler();
		return;
	}
	memcpy(message, info_data, info_data_length);
	transmit_message(INFO_MESSAGE_ID, FDCAN_DLC_BYTES_64, message);
}

void write_error_message(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	write_formatted_message(ERROR_MESSAGE_ID, format, args);
	va_end(args);
}

void write_info_message(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	write_formatted_message(INFO_MESSAGE_ID, format, args);
	va_end(args);
}

static void write_formatted_message(uint32_t identifier, const char *format, va_list args)
{
	char message[64] = {0};
	if (format == NULL)
	{
		Error_Handler();
		return;
	}
	int formatted_length = vsnprintf(message, sizeof(message), format, args);
	if (formatted_length < 0)
	{
		Error_Handler();
		return;
	}
	if (formatted_length >= (int)sizeof(message))
	{
		message[sizeof(message) - 4U] = '.';
		message[sizeof(message) - 3U] = '.';
		message[sizeof(message) - 2U] = '.';
		message[sizeof(message) - 1U] = '\0';
	}
	transmit_message(identifier, FDCAN_DLC_BYTES_64, (const uint8_t *)message);
}

void write_blackbox_log(LogLevel level, LogType type, const void *data, size_t data_size)
{
	blackbox_log_message_t message = {0};
	size_t expected_data_size;
	if (level > LOG_LEVEL_ERROR)
	{
		Error_Handler();
		return;
	}
	switch (type)
	{
		case LOG_TYPE_G4_I2C_ERROR:
			expected_data_size = sizeof(log_g4_i2c_error_t);
			break;
		case LOG_TYPE_G4_ENCODER_MAGNET_STATUS:
			expected_data_size = sizeof(log_g4_encoder_magnet_status_t);
			break;
		case LOG_TYPE_G4_UNKNOWN_FDCAN_MESSAGE:
			expected_data_size = sizeof(log_g4_unknown_fdcan_message_t);
			break;
		case LOG_TYPE_G4_INVALID_MUX_CHANNEL:
			expected_data_size = sizeof(log_g4_invalid_mux_channel_t);
			break;
		default:
			Error_Handler();
			return;
	}
	if ((data_size != expected_data_size) || (data == NULL))
	{
		Error_Handler();
		return;
	}

	message.log_level = (uint8_t)level;
	message.log_type = (uint8_t)type;
	if (data_size != 0U)
		memcpy(message.data, data, data_size);

	transmit_message(LOG_MESSAGE_ID, FDCAN_DLC_BYTES_24, (const uint8_t *)&message);
}

void transmit_data_message(uint8_t *data)
{
	if (data == NULL)
	{
		Error_Handler();
		return;
	}
	transmit_message(DATA_MESSAGE_ID, FDCAN_DLC_BYTES_12, data);
}

static void transmit_message(uint32_t identifier, uint32_t data_length, const uint8_t *data)
{
	FDCAN_TxHeaderTypeDef header = TxHeader;
	header.Identifier = identifier;
	header.DataLength = data_length;
	if (HAL_FDCAN_AddMessageToTxFifoQ(&hfdcan2, &header, (uint8_t *)data) != HAL_OK)
	{
		Error_Handler();
	}
}

void process_received_message()
{
	uint8_t buffer[64] = {0};	// Temporary buffer to collect data from all sensors

	switch(RxHeader.Identifier)
	{
		case REQUEST_MESSAGE_ID:
			unknown_message_logged = 0U;
			memcpy(buffer, encoder_get_buffer_pointer(), sizeof(encoder_buffer.memory_0)); // Copy the encoder data to the buffer
			// @TODO: Add additional sensors when hardware installed
			// @TODO: Adjust the length of the data to be sent based on the number of sensors
			transmit_data_message(buffer);
			break;
		default:
			DEBUG_PRINTF("G4: Unknown FDCAN message ID: 0x%03X\n",
					(unsigned int)RxHeader.Identifier);
			write_error_message("G4: Unknown FDCAN message ID: 0x%03X\n",
					(unsigned int)RxHeader.Identifier);
			if ((unknown_message_logged == 0U)
					|| (last_unknown_message_id != RxHeader.Identifier))
			{
				log_g4_unknown_fdcan_message_t log_data = {
						.identifier = RxHeader.Identifier
				};
				write_blackbox_log(LOG_LEVEL_ERROR, LOG_TYPE_G4_UNKNOWN_FDCAN_MESSAGE,
						&log_data, sizeof(log_data));
				last_unknown_message_id = RxHeader.Identifier;
				unknown_message_logged = 1U;
			}
			break;
	}
}
