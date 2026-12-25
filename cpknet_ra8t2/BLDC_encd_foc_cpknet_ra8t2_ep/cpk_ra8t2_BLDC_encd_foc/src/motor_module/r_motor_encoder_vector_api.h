/*
 * r_motor_encoder_vector_api.h
 *
 *  Created on: Sep 26, 2025
 *      Author: a5142586
 */

#ifndef MOTOR_MODULE_R_MOTOR_ENCODER_VECTOR_API_H_
#define MOTOR_MODULE_R_MOTOR_ENCODER_VECTOR_API_H_

/* Error status */
#define     MOTOR_ENCODER_VECTOR_ERROR_NONE              (0x0000)
#define     MOTOR_ENCODER_VECTOR_ERROR_OVER_CURRENT_HW   (0x0001)
#define     MOTOR_ENCODER_VECTOR_ERROR_OVER_VOLTAGE      (0x0002)
#define     MOTOR_ENCODER_VECTOR_ERROR_OVER_SPEED        (0x0004)
#define     MOTOR_ENCODER_VECTOR_ERROR_HALL_TIMEOUT      (0x0008)
#define     MOTOR_ENCODER_VECTOR_ERROR_BEMF_TIMEOUT      (0x0010)
#define     MOTOR_ENCODER_VECTOR_ERROR_HALL_PATTERN      (0x0020)
#define     MOTOR_ENCODER_VECTOR_ERROR_BEMF_PATTERN      (0x0040)
#define     MOTOR_ENCODER_VECTOR_ERROR_LOW_VOLTAGE       (0x0080)
#define     MOTOR_ENCODER_VECTOR_ERROR_OVER_CURRENT_SW   (0x0100)
#define     MOTOR_ENCODER_VECTOR_ERROR_UNKNOWN           (0xffff)

/***********************************************************************************************************************
* Global structure
***********************************************************************************************************************/
/* Control types */
typedef enum
{
    MOTOR_CTRL_TYPE_POS             = 0,
    MOTOR_CTRL_TYPE_SPEED           = 1
} e_mtr_ctrl_type_t;

#endif /* MOTOR_MODULE_ENCODER_VECTOR_RX_R_MOTOR_ENCODER_VECTOR_API_H_ */
