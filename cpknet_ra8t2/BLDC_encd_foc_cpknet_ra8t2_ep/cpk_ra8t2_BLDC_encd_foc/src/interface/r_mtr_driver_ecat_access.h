/*
 * r_mtr_driver_ecat_access.h
 *
 *  Created on: Sep 26, 2025
 *      Author: a5142586
 */

#ifndef INTERFACE_R_MTR_DRIVER_ECAT_ACCESS_H_
#define INTERFACE_R_MTR_DRIVER_ECAT_ACCESS_H_

#include "rm_motor_encoder.h"
#include "mtr_main.h"
#include "rm_motor_api.h"
#include "r_motor_encoder_vector_api.h"

#define MTR_POSITION_COMMAND_MODE_DEFAULT (MOTOR_POSITION_CTRL_MODE_TRAPEZOID)

/* Error Code Conversion */
#if defined (MOTOR_TYPE_BLDC_ENCODER)
#define  MTR_ERROR_NONE              (MOTOR_ENCODER_VECTOR_ERROR_NONE)
#define  MTR_ERROR_OVER_CURRENT_HW   (MOTOR_ENCODER_VECTOR_ERROR_OVER_CURRENT_HW)
#define  MTR_ERROR_OVER_VOLTAGE      (MOTOR_ENCODER_VECTOR_ERROR_OVER_VOLTAGE)
#define  MTR_ERROR_OVER_SPEED        (MOTOR_ENCODER_VECTOR_ERROR_OVER_SPEED)
#define  MTR_ERROR_UNDER_VOLTAGE     (MOTOR_ENCODER_VECTOR_ERROR_LOW_VOLTAGE)
#define  MTR_ERROR_OVER_CURRENT_SW   (MOTOR_ENCODER_VECTOR_ERROR_OVER_CURRENT_SW)
#else
#define  MTR_ERROR_NONE              (MOTOR_ERROR_NONE)
#define  MTR_ERROR_OVER_CURRENT_HW   (MOTOR_ERROR_OVER_CURRENT_HW)
#define  MTR_ERROR_OVER_VOLTAGE      (MOTOR_ERROR_OVER_VOLTAGE)
#define  MTR_ERROR_OVER_SPEED        (MOTOR_ERROR_OVER_SPEED)
#define  MTR_ERROR_UNDER_VOLTAGE     (MOTOR_ERROR_UNDER_VOLTAGE)
#define  MTR_ERROR_OVER_CURRENT_SW   (MOTOR_ERROR_OVER_CURRENT_SW)
#endif

typedef struct st_ecat_motor_api
{
#if defined (MOTOR_TYPE_BLDC_ENCODER)
   
    void  (* PositionCommandModeSet)(const motor_instance_t  * p_instance, uint8_t u1_position_command_mode);
    void  (* CtrlTypeSet)(const motor_instance_t  * p_instance, uint8_t ctrl_type);
    fsp_err_t  (* MotorStart)(motor_ctrl_t * const p_ctrl);
    fsp_err_t  (* MotorStop)(motor_ctrl_t * const p_ctrl);
    fsp_err_t  (* MotorErrorCancel)(motor_ctrl_t * const p_ctrl);
    fsp_err_t  (* MotorReset)(motor_ctrl_t * const p_ctrl);
    float (* PositionGet)(const motor_instance_t  * p_instance);
    void  (* PositionSet)(const motor_instance_t  * p_instance, int16_t f4_ref_position);
    float (* SpeedGet)(const motor_instance_t  * p_instance);
    void  (* SpeedSet)(const motor_instance_t  * p_instance, float f4_ref_speed);
    uint8_t  (* StatusGet)(motor_instance_t  * p_instance);
    uint16_t (* ErrorStatusGet)(motor_instance_t  * p_instance);
#elif defined (MOTOR_TYPE_BLDC_TAMAGAWA)
    void  (* PositionCommandModeSet)(st_resolver_vector_control_t *p_st_resolver_vector, uint8_t u1_position_command_mode);
    void  (* CtrlTypeSet)(st_resolver_vector_control_t * p_st_resolver_vector, uint8_t ctrl_type);
    void  (* MotorStart)(st_resolver_vector_control_t *p_st_resolver_vector);
    void  (* MotorStop)(st_resolver_vector_control_t *p_st_resolver_vector);
    void  (* MotorErrorCancel)(st_resolver_vector_control_t *p_st_resolver_vector);
    void  (* MotorReset)(st_resolver_vector_control_t *p_st_resolver_vector);
    float (* PositionGet)(st_resolver_vector_control_t *p_st_resolver_vector);
    void  (* PositionSet)(st_resolver_vector_control_t *p_st_resolver_vector, float f4_ref_position);
    float (* SpeedGet)(st_resolver_vector_control_t *p_st_resolver_vector);
    void  (* SpeedSet)(st_resolver_vector_control_t *p_st_resolver_vector, float f4_ref_speed);
    uint8_t  (* StatusGet)(st_resolver_vector_control_t *p_st_resolver_vector);
    uint16_t (* ErrorStatusGet)(st_resolver_vector_control_t * p_st_resolver_vector);
#endif
} st_ecat_motor_api_t;

typedef enum
{
    MTR_ECAT_SUCCESS = 0,
    MTR_ECAT_FAIL,                                       // System failed (eg. cannot reserve memory by malloc)
    MTR_ECAT_ERR_NOT_SUPPORT,                            // The API is not supported this type control.
    MTR_ECAT_ERR_NOT_OPEN                                // Motor ecat instance not created
} e_mtr_ecat_ret_t;

typedef struct st_ecat_param_buffer
{
#if defined (MOTOR_TYPE_BLDC_ENCODER)
    //st_encoder_vector_control_t * p_st_foc;
    motor_instance_t * p_st_foc;
#elif defined (MOTOR_TYPE_BLDC_TAMAGAWA)
//    st_resolver_vector_control_t * p_st_foc;
#endif
    float       f4_ref_position;
    float       f4_actual_position;
    float       f4_profile_speed;
    float       f4_ref_acceleration;
    float       f4_ref_deceleration;
    uint8_t     u1_calibration_flag;
    st_ecat_motor_api_t const * p_api;
} st_ecat_param_buffer_t;
#if defined (MOTOR_TYPE_BLDC_ENCODER)
e_mtr_ecat_ret_t R_MTR_ECAT_Open(motor_instance_t *p_st_srfoc);
#else
e_mtr_ecat_ret_t R_MTR_ECAT_Open(motor_instance_t *p_st_srfoc);
#endif

/***********************************************************************************************************************
* Function Name : RM_MOTOR_POSITION_ControlCtrlTypeSet
* Description   : Set Control Type Command for ethercat
* Arguments     : none
* Return Value  : uint8_t motor position profile status
***********************************************************************************************************************/


void RM_MOTOR_POSITION_ControlCtrlTypeSet(const motor_instance_t * p_instance,uint8_t ctrl_type);
uint16_t RM_MOTOR_ENCODER_VECTOR_ErrorStatusGet(motor_instance_t  * p_instance);

/***********************************************************************************************************************
* Function Name : R_MTR_ECAT_SetProfileSpeed
* Description   : Set profile speed reference
* Arguments     : float profile speed  [rpm]
* Return Value  : None
***********************************************************************************************************************/
e_mtr_ecat_ret_t R_MTR_ECAT_SetProfileSpeed(float f4_profile_speed);

/***********************************************************************************************************************
* Function Name : R_MTR_ECAT_SetAcceleration
* Description   : Set acceleration reference
* Arguments     : float acceleration reference [rot/s^2]
* Return Value  : None
***********************************************************************************************************************/
e_mtr_ecat_ret_t R_MTR_ECAT_SetAcceleration(float f4_ref_acceleration);
/***********************************************************************************************************************
* Function Name : R_MTR_ECAT_SetDeceleration
* Description   : Set deceleration reference
* Arguments     : float deceleration reference [rot/s^]
* Return Value  : None
***********************************************************************************************************************/
e_mtr_ecat_ret_t R_MTR_ECAT_SetDeceleration(float f4_deceleration);
/***********************************************************************************************************************
* Function Name : R_MTR_ECAT_SetActualPosition
* Description   : Set actual position
* Arguments     : float actual position [deg]
* Return Value  : None
***********************************************************************************************************************/
e_mtr_ecat_ret_t R_MTR_ECAT_SetActualPosition(float f4_actual_position);

#endif /* INTERFACE_R_MTR_DRIVER_ECAT_ACCESS_H_ */
