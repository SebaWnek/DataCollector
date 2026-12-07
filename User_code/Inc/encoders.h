/*
 * encoders.h
 *
 *  Created on: 5 gru 2026
 *      Author: sebaw
 */

#ifndef INC_ENCODERS_H_
#define INC_ENCODERS_H_

#include "stdint.h"

#define ENCODER_COUNT 5U

#define AXIS_1_MUX_CHANNEL 7U
#define AXIS_2_MUX_CHANNEL 6U
#define AXIS_3_MUX_CHANNEL 5U
#define AXIS_4_MUX_CHANNEL 4U
#define AXIS_5_MUX_CHANNEL 3U

typedef struct {
	uint8_t ready_memory;
	uint16_t memory_0[ENCODER_COUNT];
	uint16_t memory_1[ENCODER_COUNT];
} encoder_buffer_t;

extern encoder_buffer_t encoder_buffer;


void encoder_init_all(void);
void encoder_check_status_all(void);
void encoder_read_angle_debug(void);
void encoder_read_angle_all(void);
uint8_t *encoder_get_buffer_pointer(void);

#endif /* INC_ENCODERS_H_ */
