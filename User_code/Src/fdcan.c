#include "fdcan.h"
#include "string.h"

FDCAN_TxHeaderTypeDef   TxHeader;
FDCAN_RxHeaderTypeDef   RxHeader;
uint8_t               	TxData[64];
uint8_t               	RxData[64];
int indx = 0;

void transmit_message();

void fdcan_init()
{
	if(HAL_FDCAN_Start(&hfdcan2)!= HAL_OK)
	{
		Error_Handler();
	}
	if (HAL_FDCAN_ActivateNotification(&hfdcan2, FDCAN_IT_RX_FIFO0_NEW_MESSAGE, 0) != HAL_OK)
	{
		/* Notification Error */
		Error_Handler();
	}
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

void transmit_data_message(uint8_t *data, uint8_t data_length)
{
	TxHeader.Identifier = DATA_MESSAGE_ID;
	TxHeader.DataLength = FDCAN_DLC_BYTES_64; // Don't know the length of the data message, so we will send the maximum length
	memset(TxData, 0, sizeof(TxData)); // Clear the TxData buffer
	memcpy(TxData, data, data_length);
	transmit_message();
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
	switch(RxHeader.Identifier)
	{
		case REQUEST_MESSAGE_ID:
			// @TODO: Process the request message and send the appropriate response
			break;
		default:
			// Unknown message ID, handle error
			DEBUG_PRINTF("G4: Unknown FDCAN message ID: 0x%03X\n", (unsigned int)RxHeader.Identifier);
			break;
	}
}
