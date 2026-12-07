#include "fdcan.h"
#include "string.h"
#include "encoders.h"

#define ENCODER_DATA_LENGTH 10 // 2 bytes for each encoder angle (5 encoders)

FDCAN_TxHeaderTypeDef   TxHeader;
FDCAN_RxHeaderTypeDef   RxHeader;
uint8_t               	TxData[64];
uint8_t               	RxData[64];
int indx = 0;

static void transmit_message();

void fdcan_init()
{
	// Initialize the TxHeader with default values
	TxHeader.Identifier = 0x0; // Default identifier, will be set before each transmission
	TxHeader.IdType = FDCAN_STANDARD_ID;
	TxHeader.TxFrameType = FDCAN_DATA_FRAME;
	TxHeader.DataLength = FDCAN_DLC_BYTES_12; // Default data length, will be set before each transmission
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
	TxHeader.Identifier = ERROR_MESSAGE_ID;
	TxHeader.DataLength = FDCAN_DLC_BYTES_5; // Assumingone byte error code and 4 bytes of additional data
	memset(TxData, 0, sizeof(TxData)); // Clear the TxData buffer
	memcpy(TxData, error_data, error_data_length);
	transmit_message();
}

void transmit_info_message(uint8_t *info_data, uint8_t info_data_length)
{
	TxHeader.Identifier = INFO_MESSAGE_ID;
	TxHeader.DataLength = FDCAN_DLC_BYTES_64; // Don't know the length of the info message, so we will send the maximum length
	memset(TxData, 0, sizeof(TxData)); // Clear the TxData buffer
	memcpy(TxData, info_data, info_data_length);
	transmit_message();
}

void transmit_data_message(uint8_t *data)
{
	// Local copies of TxHeader and TxData to avoid potential issues with concurrent access as data is sent from ISR
	FDCAN_TxHeaderTypeDef   TxHeader_local = TxHeader;

	TxHeader_local.Identifier = DATA_MESSAGE_ID;
	TxHeader_local.DataLength = FDCAN_DLC_BYTES_12; // Don't know the length of the data message, so we will send the maximum length
	if (HAL_FDCAN_AddMessageToTxFifoQ(&hfdcan2, &TxHeader_local, data) != HAL_OK)
	{
		/* Transmission request Error */
		Error_Handler();
	}
}

void transmit_message()
{
	if (HAL_FDCAN_AddMessageToTxFifoQ(&hfdcan2, &TxHeader, TxData) != HAL_OK)
	{
		/* Transmission request Error */
		Error_Handler();
	}
}

void process_received_message()
{
	uint8_t buffer[64] = {0};	// Temporary buffer to collect data from all sensors

	switch(RxHeader.Identifier)
	{
		case REQUEST_MESSAGE_ID:
			memcpy(buffer, encoder_get_buffer_pointer(), sizeof(encoder_buffer.memory_0)); // Copy the encoder data to the buffer
			// @TODO: Add additional sensors when hardware installed
			// @TODO: Adjust the length of the data to be sent based on the number of sensors
			transmit_data_message(buffer);
			break;
		default:
			// Unknown message ID, handle error
			DEBUG_PRINTF("G4: Unknown FDCAN message ID: 0x%03X\n", (unsigned int)RxHeader.Identifier);
			break;
	}
}
