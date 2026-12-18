#ifndef FDCAN_H
#define FDCAN_H

#include "stdint.h"
#include "main.h"
#include "blackbox.h"
/*
 * Messages from G4 to H7
 */
#define ERROR_MESSAGE_ID 0x001U // Report error to the PC
#define LOG_MESSAGE_ID 0x002U   // Log message to the blackbox
#define INFO_MESSAGE_ID 0x101U	// Send message to PC only
#define DATA_MESSAGE_ID 0x201U	// Message with sensors data

/*
 * Messages from H7 to G4
 */
#define REQUEST_MESSAGE_ID 0x202U // Request data from G4

extern FDCAN_TxHeaderTypeDef   	TxHeader;
extern FDCAN_RxHeaderTypeDef   	RxHeader;
extern uint8_t               	TxData[64];
extern uint8_t               	RxData[64];

void transmit_error_message(uint8_t *error_data, uint8_t error_data_length);
void transmit_info_message(uint8_t *info_data, uint8_t info_data_length);
void write_error_message(const char *format, ...);
void write_info_message(const char *format, ...);
void write_blackbox_log(LogLevel level, LogType type, const void *data, size_t data_size);
void transmit_data_message(uint8_t *data);
void process_received_message();
void fdcan_init();

#endif /* FDCAN_H */
