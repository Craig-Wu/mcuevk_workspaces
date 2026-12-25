/*
 * r_motor_encoder_vector_statemachine.h
 *
 *  Created on: Sep 26, 2025
 *      Author: a5142586
 */

#ifndef MOTOR_MODULE_R_MOTOR_ENCODER_VECTOR_STATEMACHINE_H_
#define MOTOR_MODULE_R_MOTOR_ENCODER_VECTOR_STATEMACHINE_H_

/***********************************************************************************************************************
* Macro definitions
***********************************************************************************************************************/
/* System modes (state) */
#define     STATEMACHINE_STATE_STOP          (0x00)
#define     STATEMACHINE_STATE_RUN           (0x01)
#define     STATEMACHINE_STATE_ERROR         (0x02)
#define     STATEMACHINE_STATE_SIZE          (3)     /* Number of states */

#endif /* MOTOR_MODULE_ENCODER_VECTOR_RX_R_MOTOR_ENCODER_VECTOR_STATEMACHINE_H_ */
