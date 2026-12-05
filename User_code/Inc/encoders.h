/*
 * encoders.h
 *
 *  Created on: 5 gru 2026
 *      Author: sebaw
 */

#ifndef INC_ENCODERS_H_
#define INC_ENCODERS_H_

#define AXIS_1_ENCODER 3U
#define AXIS_2_ENCODER 4U
#define AXIS_3_ENCODER 5U
#define AXIS_4_ENCODER 6U
#define AXIS_5_ENCODER 7U

void encoder_init_all(void);
void encoder_check_status_all(void);
void encoder_read_angle_debug(void);

#endif /* INC_ENCODERS_H_ */
