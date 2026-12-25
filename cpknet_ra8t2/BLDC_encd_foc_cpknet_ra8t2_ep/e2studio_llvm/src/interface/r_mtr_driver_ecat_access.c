/*
 * r_mtr_driver_ecat_access.c
 *
 *  Created on: Sep 26, 2025
 *      Author: a5142586
 */

/* Standard library headers */
#include <stdint.h>
#include <math.h>

/* Main associated header file */
#include "r_mtr_driver_ecat_access.h"
#include "rm_motor_encoder.h"
#include "mtr_main.h"
#include "hal_data.h"


extern uint16_t    g_u2_chk_error;
extern   motor_position_extended_cfg_t g_user_motor_position_extended_cfg;
extern   motor_current_cfg_t g_user_motor_current_cfg;
extern   motor_sense_encoder_extended_cfg_t g_user_motor_sense_encoder_extended_cfg;
extern   motor_angle_cfg_t g_user_motor_angle_cfg;

static   motor_angle_instance_t const    *p_angle_instance;

st_ecat_param_buffer_t ecat_param_buffer;

const st_ecat_motor_api_t ecat_motor_api =
{
#if defined (MOTOR_TYPE_BLDC_ENCODER)
    .PositionCommandModeSet = RM_MOTOR_POSITION_ControlModeSetCommand,//RM_MOTOR_POSITION_ControlModeSet,//R_MOTOR_ENCODER_VECTOR_PositionCommandModeSet,
    .CtrlTypeSet            = RM_MOTOR_POSITION_ControlCtrlTypeSet,//R_MOTOR_ENCODER_VECTOR_CtrlTypeSet,
    .MotorStart             = RM_MOTOR_ENCODER_Run,
    .MotorStop              = RM_MOTOR_ENCODER_Stop,
    .MotorErrorCancel       = RM_MOTOR_ENCODER_Reset,
    .MotorReset             = RM_MOTOR_ENCODER_Reset,
    .PositionGet            = RM_MOTOR_ENCODER_POSITION_PositionGet,
    .PositionSet            = RM_MOTOR_ENCODER_POSITION_PositionReferenceSet,//R_MOTOR_ENCODER_VECTOR_PositionSet,
    .SpeedGet               = RM_MOTOR_ENCODER_Speed_Re,
    .SpeedSet               = RM_MOTOR_ENCODER_Speed_SPEEDReferenceSet,//R_MOTOR_ENCODER_VECTOR_SpeedSet,
    .StatusGet              = RM_MOTOR_ENCODER_StatusGet_Re,
    .ErrorStatusGet         = RM_MOTOR_ENCODER_VECTOR_ErrorStatusGet,
#elif defined (MOTOR_TYPE_BLDC_TAMAGAWA)
    .PositionCommandModeSet = R_MOTOR_RESOLVER_VECTOR_PositionCommandModeSet,
    .CtrlTypeSet            = R_MOTOR_RESOLVER_VECTOR_CtrlTypeSet,
    .MotorStart             = R_MOTOR_RESOLVER_VECTOR_MotorStart,
    .MotorStop              = R_MOTOR_RESOLVER_VECTOR_MotorStop,
    .MotorErrorCancel       = R_MOTOR_RESOLVER_VECTOR_MotorErrorCancel,
    .MotorReset             = R_MOTOR_RESOLVER_VECTOR_MotorReset,
    .PositionGet            = R_MOTOR_RESOLVER_VECTOR_PositionGet,
    .PositionSet            = R_MOTOR_RESOLVER_VECTOR_PositionSet,
    .SpeedGet               = R_MOTOR_RESOLVER_VECTOR_SpeedGet,
    .SpeedSet               = R_MOTOR_RESOLVER_VECTOR_SpeedSet,
    .StatusGet              = R_MOTOR_RESOLVER_VECTOR_StatusGet,
    .ErrorStatusGet         = R_MOTOR_RESOLVER_VECTOR_ErrorStatusGet,
#endif

};

/***********************************************************************************************************************
* Function Name : RM_MOTOR_POSITION_ControlCtrlTypeSet
* Description   : Set Control Type Command for ethercat
* Arguments     : none
* Return Value  : uint8_t motor position profile status
***********************************************************************************************************************/

void RM_MOTOR_POSITION_ControlCtrlTypeSet(const motor_instance_t * p_instance,uint8_t ctrl_type)
{

    p_angle_instance    = g_user_motor_current_cfg.p_motor_angle_instance;

    if (RM_MOTOR_ENCODER_StatusGet_Re(p_instance) == MOTOR_ENCODER_CTRL_RUN)
      {
          return;
      }

    switch (ctrl_type)
    {
        case 0:
        {

            if (g_user_motor_sense_encoder_extended_cfg.loop_mode == LOOP_POSITION)
                                 {
                g_user_motor_sense_encoder_extended_cfg.loop_mode = MOTOR_SENSE_ENCODER_LOOP_SPEED;
                p_angle_instance->p_api->parameterUpdate(p_angle_instance->p_ctrl, &g_user_motor_angle_cfg);
                                 }
            /*rm_motor_encoder.h */
            break;
        }
        case 1:
        {
            if (g_user_motor_sense_encoder_extended_cfg.loop_mode == LOOP_SPEED)
                     {
                g_user_motor_sense_encoder_extended_cfg.loop_mode = MOTOR_SENSE_ENCODER_LOOP_POSITION;
                p_angle_instance->p_api->parameterUpdate(p_angle_instance->p_ctrl, &g_user_motor_angle_cfg);
                     }

            break;
        }
        default:
        {
            /* Do nothing */
        }
    }
}

/**********************************************************************************************************************
 * Function Name: RM_MOTOR_ENCODER_VECTOR_ErrorStatusGet
 * Description  : Get current error status
 * Arguments    : p_st_encoder_vector    - The pointer to the motor control management data structure
 * Return Value : Error status
 *********************************************************************************************************************/
//uint16_t RM_MOTOR_ENCODER_VECTOR_ErrorStatusGet(void)
uint16_t RM_MOTOR_ENCODER_VECTOR_ErrorStatusGet(motor_instance_t  * p_instance)
{
    return (g_u2_chk_error);
} /* End of function R_MOTOR_ENCODER_VECTOR_ErrorStatusGet */

/***********************************************************************************************************************
* Function Name : R_MTR_ECAT_Open
* Description   : Initilaize ethercat motorinterface
* Arguments     : pointer to motor vector control
* Return Value  : None
***********************************************************************************************************************/
#if defined (MOTOR_TYPE_BLDC_ENCODER)
e_mtr_ecat_ret_t R_MTR_ECAT_Open(motor_instance_t *p_st_srfoc)
#else
e_mtr_ecat_ret_t R_MTR_ECAT_Open(motor_instance_t *p_st_srfoc)
#endif
{
    if(p_st_srfoc == NULL)
    {
        return (MTR_ECAT_ERR_NOT_SUPPORT);
    }

    ecat_param_buffer.p_st_foc = p_st_srfoc;
    ecat_param_buffer.u1_calibration_flag = false;
    ecat_param_buffer.p_api = &ecat_motor_api;

    return (MTR_ECAT_SUCCESS);
}


/***********************************************************************************************************************
* Function Name : R_MTR_ECAT_SetProfileSpeed
* Description   : Set profile speed reference
* Arguments     : float profile speed  [rpm]
* Return Value  : None
***********************************************************************************************************************/
e_mtr_ecat_ret_t R_MTR_ECAT_SetProfileSpeed(float f4_profile_speed)
{
    motor_position_instance_ctrl_t * p_instance_ctrl = ecat_param_buffer.p_st_foc->p_cfg->p_motor_speed_instance->p_cfg->p_position_instance->p_ctrl;
    if(ecat_param_buffer.p_st_foc == NULL)
    {
        return (MTR_ECAT_ERR_NOT_OPEN);
    }

    ecat_param_buffer.f4_profile_speed = f4_profile_speed;

    /* Setup accel max speed */
  
    p_instance_ctrl->st_profiling.f4_accel_max_speed_buff= f4_profile_speed * ((2.0f * 3.1415926535f)/60);
   
} /* End of function R_MTR_ECAT_SetProfileSpeed */
/***********************************************************************************************************************
* Function Name : R_MTR_ECAT_SetAcceleration
* Description   : Set acceleration reference
* Arguments     : float acceleration reference [rpm/s]
* Return Value  : None
***********************************************************************************************************************/
e_mtr_ecat_ret_t R_MTR_ECAT_SetAcceleration(float f4_ref_acceleration)
{
    motor_position_instance_ctrl_t * p_instance_ctrl = ecat_param_buffer.p_st_foc->p_cfg->p_motor_speed_instance->p_cfg->p_position_instance->p_ctrl;

    if(ecat_param_buffer.p_st_foc == NULL)
    {
        return (MTR_ECAT_ERR_NOT_OPEN);
    }

    ecat_param_buffer.f4_ref_acceleration = f4_ref_acceleration;

    /* Setup acceleration time  */
    p_instance_ctrl->st_profiling.f4_accel_time_buff=(( p_instance_ctrl->st_profiling.f4_accel_max_speed*(60/(2.0f * 3.1415926535f)))/ f4_ref_acceleration);
    return (MTR_ECAT_SUCCESS);
} /* End of function R_MTR_ECAT_SetAcceleration */

/***********************************************************************************************************************
* Function Name : R_MTR_ECAT_SetDeceleration
* Description   : Set deceleration reference
* Arguments     : float deceleration reference [rot/s^]
* Return Value  : None
***********************************************************************************************************************/
e_mtr_ecat_ret_t R_MTR_ECAT_SetDeceleration(float f4_ref_deceleration)
{
    if(ecat_param_buffer.p_st_foc == NULL)
    {
        return (MTR_ECAT_ERR_NOT_OPEN);
    }

    ecat_param_buffer.f4_ref_deceleration = f4_ref_deceleration;

    /* Setup deceleration time */
    // Do nothing

    return (MTR_ECAT_SUCCESS);
} /* End of function R_MTR_ECAT_SetDeceleration */
/***********************************************************************************************************************
* Function Name : R_MTR_ECAT_SetActualPosition
* Description   : Set actual position
* Arguments     : float actual position [deg]
* Return Value  : None
***********************************************************************************************************************/
e_mtr_ecat_ret_t R_MTR_ECAT_SetActualPosition(float f4_actual_position)
{

    motor_encoder_instance_ctrl_t   * p_ctrl         = (motor_encoder_instance_ctrl_t *) ecat_param_buffer.p_st_foc->p_ctrl;
    if(ecat_param_buffer.p_st_foc == NULL)
    {
        return (MTR_ECAT_ERR_NOT_OPEN);
    }

    ecat_param_buffer.f4_actual_position = f4_actual_position *((2.0f * 3.1415926535f)/360.0f);

    /* Setup actual position */
    RM_MOTOR_ENCODER_POSITION_PositionSet(p_ctrl->p_cfg->p_motor_speed_instance->p_cfg->p_position_instance->p_ctrl, (int16_t)ecat_param_buffer.f4_actual_position);

    return (MTR_ECAT_SUCCESS);
} /* End of function R_MTR_ECAT_SetActualPosition */
