/*
* This source file is part of the EtherCAT Slave Stack Code licensed by Beckhoff Automation GmbH & Co KG, 33415 Verl, Germany.
* The corresponding license agreement applies. This hint shall not be removed.
*/

/**
\addtogroup SampleAppl Sample Application
@{
*/

/**
\file Sampleappl.c
\author EthercatSSC@beckhoff.com
\brief Implementation

\version 5.12

<br>Changes to version V5.11:<br>
V5.12 ECAT1: update SM Parameter measurement (based on the system time), enhancement for input only devices and no mailbox support, use only 16Bit pointer in process data length caluclation<br>
V5.12 ECAT2: big endian changes<br>
V5.12 EOE1: move icmp sample to the sampleappl,add EoE application interface functions<br>
V5.12 EOE2: prevent static ethernet buffer to be freed<br>
V5.12 EOE3: fix memory leaks in sample ICMP application<br>
V5.12 FOE1: update new interface,move the FoE sample to sampleappl,add FoE application callback functions<br>
<br>Changes to version V5.10:<br>
V5.11 ECAT11: create application interface function pointer, add eeprom emulation interface functions<br>
V5.11 ECAT4: enhance SM/Sync monitoring for input/output only slaves<br>
<br>Changes to version V5.01:<br>
V5.10 ECAT10: Add missing include 'objdef.h'<br>
              Add process data size calculation to sampleappl<br>
V5.10 ECAT6: Add "USE_DEFAULT_MAIN" to enable or disable the main function<br>
V5.10 FC1100: Stop stack if hardware init failed<br>
<br>Changes to version V5.0:<br>
V5.01 APPL2: Update Sample Application Output mapping<br>
V5.0: file created
*/


/*-----------------------------------------------------------------------------------------
------
------    Includes
------
-----------------------------------------------------------------------------------------*/
//#include "platform.h"
#include "ecat_def.h"
#include "applInterface.h"


#include "cia402appl.h"
#include "cia402sample.h"

#include "r_motor_encoder_vector_statemachine.h"
#include "r_mtr_driver_ecat_access.h"
#include "r_motor_encoder_vector_api.h"
#include "r_motor_position_profiling.h"

/*--------------------------------------------------------------------------------------
------
------    local types and defines
------
--------------------------------------------------------------------------------------*/
typedef struct
{
	int32_t		TargetPosition;
	int32_t		PositionActualValue;
	int32_t		TargetVelocity;
	int32_t		VelocityActualValue;
}TAxis;



/*-----------------------------------------------------------------------------------------
------
------    local variables and constants
------
-----------------------------------------------------------------------------------------*/
extern TCiA402Axis       LocalAxes[MAX_AXES];


TAxis LocalAxis[MAX_AXES];

uint16_t error_status_buf = MTR_ERROR_NONE;
//static void DummyMotor(uint32_t channel);

UINT16 CiA402_StateTransition1(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition2(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition3(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition4(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition5(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition6(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition7(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition8(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition9(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition10(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition11(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition12(TCiA402Axis *pCiA402Axis);
void CiA402_LocalError(UINT16 ErrorCode);
UINT16 CiA402_StateTransition14(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition15(TCiA402Axis *pCiA402Axis);
UINT16 CiA402_StateTransition16(TCiA402Axis *pCiA402Axis);
BOOL s_chek_position_limit(TCiA402Axis *pCiA402Axis);

REAL32 s_digitdown_int32(INT32 digit);
REAL32 s_digitdown_uint32(UINT32 digit);

extern st_ecat_param_buffer_t ecat_param_buffer;            //heaven
/*-----------------------------------------------------------------------------------------
------
------    application specific functions
------
-----------------------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------------------
------
------    generic functions
------
-----------------------------------------------------------------------------------------*/
/////////////////////////////////////////////////////////////////////////////////////////
/**
 \brief    CiA402_DummyMotionControl
 \brief this functions provides an simple feedback functionality
*////////////////////////////////////////////////////////////////////////////////////////
void CiA402_DummyMotionControl(TCiA402Axis *pCiA402Axis, UINT16 i)
{
	/************* DUMMY MOTION CONTROL ****************/

	/* update actual value's */
	pCiA402Axis->Objects.objPositionActualValue = LocalAxis[i].PositionActualValue;
	pCiA402Axis->Objects.objVelocityActualValue = LocalAxis[i].VelocityActualValue;

	/* if axis function enabled */
	if(	((pCiA402Axis->bAxisFunctionEnabled) && (pCiA402Axis->bLowLevelPowerApplied))
		&& ((pCiA402Axis->bHighLevelPowerApplied) && !(pCiA402Axis->bBrakeApplied)) )
	{
		/* execute mode request										*/
		/*----------------------------------------------------------*/
		switch( pCiA402Axis->Objects.objModesOfOperationDisplay )
		{
			/* position mode */
			case CYCLIC_SYNC_POSITION_MODE:
				/* if not exceed internal limits */
				if((pCiA402Axis->Objects.objSoftwarePositionLimit.i32MaxLimit> pCiA402Axis->Objects.objPositionActualValue
					|| pCiA402Axis->Objects.objPositionActualValue > pCiA402Axis->Objects.objTargetPosition) &&
					(pCiA402Axis->Objects.objSoftwarePositionLimit.i32MinLimit < pCiA402Axis->Objects.objPositionActualValue
					|| pCiA402Axis->Objects.objPositionActualValue < pCiA402Axis->Objects.objTargetPosition))
				{
					/* clear internal limit flag */
					pCiA402Axis->Objects.objStatusWord &= ~STATUSWORD_INTERNAL_LIMIT;
					/* execute position control */
					LocalAxis[i].TargetPosition = pCiA402Axis->Objects.objTargetPosition;
				}else{
					/* set internal limit flag */
					pCiA402Axis->Objects.objStatusWord |= STATUSWORD_INTERNAL_LIMIT;
				}
			break;

			/* velocity mode */
			case CYCLIC_SYNC_VELOCITY_MODE:
				/* execute velocity control */
				LocalAxis[i].TargetVelocity = pCiA402Axis->Objects.objTargetVelocity;
			/* torque mode */
			case CYCLIC_SYNC_TORQUE_MODE:
			/* other */
			default:
				/* do nothing (not supported) */
			break;
		}
	}

	/* Accept new mode of operation */
	pCiA402Axis->Objects.objModesOfOperationDisplay = pCiA402Axis->Objects.objModesOfOperation;
}

UINT16 CiA402_StateTransition1(TCiA402Axis *pCiA402Axis)
{
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition1 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	return 0;
}

UINT16 CiA402_StateTransition2(TCiA402Axis *pCiA402Axis)
{
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition2 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	return 0;
}

UINT16 CiA402_StateTransition3(TCiA402Axis *pCiA402Axis)
{
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition3 Pass\n",pCiA402Axis->u16AxisNum);
#endif
#if(ECAT_CFG_MTR_CALIBRATION_ENABLE == 1)
	if(ecat_param_buffer.u1_calibration_flag == FALSE)
	{
		r_app_rmw_startup_calib_start();
	}
#endif
	return 0;
}

UINT16 CiA402_StateTransition4(TCiA402Axis *pCiA402Axis)
{
	st_ecat_motor_api_t const * p_motor_api = ecat_param_buffer.p_api;
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition4 Pass\n",pCiA402Axis->u16AxisNum);
#endif
#if(ECAT_CFG_MTR_CALIBRATION_ENABLE == 1)
	if(r_app_rmw_startup_calib_is_running() == TRUE)
	{
		return 1;	// wait calibration finished
	}
	ecat_param_buffer.u1_calibration_flag = TRUE;
#endif
	switch( pCiA402Axis->Objects.objModesOfOperationDisplay )
	{
	case PROFILE_POSITION_MODE:	/* pfofile  position mode */
	case HOMING_MODE:	/* homing mode */
	case CYCLIC_SYNC_POSITION_MODE:	/* cyclic position mode */
		/* set position state "TRAPEZOID" or "STEP"*/
		
		(p_motor_api->PositionCommandModeSet)(ecat_param_buffer.p_st_foc, MOTOR_POSITION_CTRL_MODE_TRAPEZOID);//heaven 接口函数
		
		(p_motor_api->CtrlTypeSet)(ecat_param_buffer.p_st_foc, LOOP_POSITION); //heaven 接口函数
		break;
	case CYCLIC_SYNC_VELOCITY_MODE: /* cyclic velocity mode */
		                       //heaven 接口函数
		(p_motor_api->CtrlTypeSet)(ecat_param_buffer.p_st_foc, LOOP_SPEED);
		break;
	default:
		break;
	}

                                                  //heaven : 电机启动函数
	(p_motor_api->MotorStart)(ecat_param_buffer.p_st_foc ->p_ctrl);
	return 0;
}

UINT16 CiA402_StateTransition5(TCiA402Axis *pCiA402Axis)
{
	st_ecat_motor_api_t const * p_motor_api = ecat_param_buffer.p_api;
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition5 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	
	(p_motor_api->MotorStop)(ecat_param_buffer.p_st_foc ->p_ctrl);
	return 0;
}

UINT16 CiA402_StateTransition6(TCiA402Axis *pCiA402Axis)
{
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition6 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	return 0;
}

UINT16 CiA402_StateTransition7(TCiA402Axis *pCiA402Axis)
{
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition7 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	return 0;
}

UINT16 CiA402_StateTransition8(TCiA402Axis *pCiA402Axis)
{
	st_ecat_motor_api_t const * p_motor_api = ecat_param_buffer.p_api;
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition8 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	
	(p_motor_api->MotorStop)(ecat_param_buffer.p_st_foc ->p_ctrl);
	return 0;
}

UINT16 CiA402_StateTransition9(TCiA402Axis *pCiA402Axis)
{
	st_ecat_motor_api_t const * p_motor_api = ecat_param_buffer.p_api;
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition9 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	
	(p_motor_api->MotorStop)(ecat_param_buffer.p_st_foc ->p_ctrl);
	return 0;
}

UINT16 CiA402_StateTransition10(TCiA402Axis *pCiA402Axis)
{
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition10 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	return 0;
}

UINT16 CiA402_StateTransition11(TCiA402Axis *pCiA402Axis)
{
	st_ecat_motor_api_t const * p_motor_api = ecat_param_buffer.p_api;
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition11 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	
	(p_motor_api->MotorStop)(ecat_param_buffer.p_st_foc ->p_ctrl);
	return 0;
}

UINT16 CiA402_StateTransition12(TCiA402Axis *pCiA402Axis)
{
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition12 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	return 0;
}

/////////////////////////////////////////////////////////////////////////////////////////
/**
 \param ErrorCode

 \brief    CiA402_LocalError
 \brief this function is called if an error was detected
*////////////////////////////////////////////////////////////////////////////////////////
void CiA402_LocalError(UINT16 ErrorCode)
{
    UINT16 counter = 0;
    for(counter = 0; counter < MAX_AXES; counter++)
    {
        if(LocalAxes[counter].bAxisIsActive)
        {
            LocalAxes[counter].i16State = STATE_FAULT_REACTION_ACTIVE;
            LocalAxes[counter].Objects.objErrorCode = ErrorCode;
        }
    }
#if(_DUMMY_ == 1)
    printf("Axis1 :StateTransition13 Pass\n");
    printf("Axis2 :StateTransition13 Pass\n");
#endif
}

UINT16 CiA402_StateTransition14(TCiA402Axis *pCiA402Axis)
{
	st_ecat_motor_api_t const * p_motor_api = ecat_param_buffer.p_api;
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition14 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	
	(p_motor_api->MotorReset)(ecat_param_buffer.p_st_foc ->p_ctrl );
	return 0;
}

UINT16 CiA402_StateTransition15(TCiA402Axis *pCiA402Axis)
{
	st_ecat_motor_api_t const * p_motor_api = ecat_param_buffer.p_api;
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition15 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	
	(p_motor_api->MotorReset)(ecat_param_buffer.p_st_foc ->p_ctrl );
	error_status_buf = MTR_ERROR_NONE;
	return 0;
}

UINT16 CiA402_StateTransition16(TCiA402Axis *pCiA402Axis)
{
	st_ecat_motor_api_t const * p_motor_api = ecat_param_buffer.p_api;
#if(_DUMMY_ == 1)
	printf("Axis%d :StateTransition16 Pass\n",pCiA402Axis->u16AxisNum);
#endif
	
	(p_motor_api->MotorStart)(ecat_param_buffer.p_st_foc ->p_ctrl);
	return 0;
}

INT16 APPL_MOTOR_MotionControl_Main(TCiA402Axis *pCiA402Axis)
{
	st_ecat_motor_api_t const * p_motor_api = ecat_param_buffer.p_api;
	/*----------------------------------------------------------------------*/
	/* Init																	*/
	/*----------------------------------------------------------------------*/
	INT16	retval	= APP_RET_NORMAL;
	UINT8	uc_mtr_state	= 0;
	UINT8   uc_pos_state;
	UINT16	us_error		= 0;
	UINT16	statusword;
	UINT16	controlword;
	float point_value;


	/*----------------------------------------------------------------------*/
	/* Execute																*/
	/*----------------------------------------------------------------------*/

	/* update actual value's */
	pCiA402Axis->Objects.objPositionActualValue = (INT32)((p_motor_api->PositionGet)(ecat_param_buffer.p_st_foc) * 10); //heaven:获取实际位置值，需要修改函数PositionGet，见r_motor_encoder_vector_api.c

	point_value= (p_motor_api->PositionGet)(ecat_param_buffer.p_st_foc) * 10;
	pCiA402Axis->Objects.objVelocityActualValue = (INT32)((p_motor_api->SpeedGet)(ecat_param_buffer.p_st_foc) * 10); //heaven:获取实际速度值，需要修改函数SpeedGet,见r_motor_encoder_vector_api.c
	/* if axis function enabled */
	if(	((pCiA402Axis->bAxisFunctionEnabled) && (pCiA402Axis->bLowLevelPowerApplied))
		&& ((pCiA402Axis->bHighLevelPowerApplied) && !(pCiA402Axis->bBrakeApplied)) )
	{
		/* get drive state */
		uc_mtr_state = (p_motor_api->StatusGet)(ecat_param_buffer.p_st_foc); //heaven:需要修改函数StatusGet,见r_motor_encoder_vector_api.c
		/* if drive @ error state */
		if( uc_mtr_state == STATEMACHINE_STATE_ERROR ){
			/* get error code and convert to CiA402 error code */
			if(error_status_buf != (p_motor_api->ErrorStatusGet)(ecat_param_buffer.p_st_foc))//heaven:需要修改函数ErrorStatusGet,见r_motor_encoder_vector_api.c
			{
				error_status_buf = (p_motor_api->ErrorStatusGet)(ecat_param_buffer.p_st_foc);//heaven:需要修改函数ErrorStatusGet,见r_motor_encoder_vector_api.c

				switch(error_status_buf)
				{
				case MTR_ERROR_OVER_CURRENT_SW:	us_error = ERROR_CONTINUOUS_OVER_CURRENT_DEVICE_INTERNAL;   break;
				case MTR_ERROR_OVER_CURRENT_HW:	us_error = ERROR_OVER_CURRENT_IN_THE_SEQUENCE;	break;
				case MTR_ERROR_OVER_VOLTAGE:	us_error = ERROR_OVER_VOLTAGE_NO_1;				break;
				case MTR_ERROR_OVER_SPEED:		us_error = ERROR_SPEED;							break;
				case MTR_ERROR_UNDER_VOLTAGE:	us_error = ERROR_UNDER_VOLTAGE_NO_1;			break;
				default:						us_error = ERROR_MOTOR_ERROR;					break;
				}
				/* notify error & switch to fault state active */
				CiA402_LocalError( us_error );
			}
			/* if drive @ run state */
		}else if( uc_mtr_state == STATEMACHINE_STATE_RUN ){
			/*----------------------------------------------------------*/
			/* execute mode request										*/
			/*----------------------------------------------------------*/
			switch( pCiA402Axis->Objects.objModesOfOperationDisplay )
			{
			case PROFILE_POSITION_MODE:	/* pfofile  position mode */
				/* if not exceed internal limits */
				if(s_chek_position_limit(pCiA402Axis) == FALSE)
				{
					/* execute position control */
	                 (p_motor_api->PositionSet)(ecat_param_buffer.p_st_foc, (short)((pCiA402Axis->Objects.objTargetPosition)/10));
#if defined (MOTOR_TYPE_BLDC_ENCODER)
					R_MTR_ECAT_SetProfileSpeed( s_digitdown_uint32(pCiA402Axis->Objects.objProfileVelocity) );
					R_MTR_ECAT_SetAcceleration( s_digitdown_uint32(pCiA402Axis->Objects.objProfileAcceleration) );
					R_MTR_ECAT_SetDeceleration( s_digitdown_uint32(pCiA402Axis->Objects.objProfileDeceleration) );
#endif
				}
				break;
			case CYCLIC_SYNC_POSITION_MODE:	/* cyclic position mode */
				/* if not exceed internal limits */
				if(s_chek_position_limit(pCiA402Axis) == FALSE)
				{
					/* execute position control */
                    (p_motor_api->PositionSet)(ecat_param_buffer.p_st_foc, (short)((pCiA402Axis->Objects.objTargetPosition)/10));
				}
				break;
			case HOMING_MODE:	/* homing mode */
				switch ( STATUSWORD_HOMING_MASK & pCiA402Axis->Objects.objStatusWord )
				{
				case STATUSWORD_HOMING_NOT_STARTED:
					if ( CONTROLWORD_HOMING_START & pCiA402Axis->Objects.objControlWord )
					{
						if(pCiA402Axis->Objects.objHomingMethod == HOMING_METHOD_37)
						{
//							R_MTR_ECAT_GetPositionPFStatus(&uc_pos_state);
							if((pCiA402Axis->Objects.objHomeOffset != 0) &&
							   (uc_pos_state == POSITION_PROFILE_STATE_STEADY))
							{
								(p_motor_api->PositionSet)(ecat_param_buffer.p_st_foc, s_digitdown_int32(pCiA402Axis->Objects.objHomeOffset));
								R_MTR_ECAT_SetActualPosition(s_digitdown_int32(pCiA402Axis->Objects.objHomeOffset));
							}
							statusword = STATUSWORD_HOMING_IN_PROGRESS;
						}
						else
						{
							statusword = STATUSWORD_HOMING_ERROR;
							return (APP_RET_ERROR);
						}
					}
					break;
					
				case STATUSWORD_HOMING_IN_PROGRESS:
					statusword = STATUSWORD_HOMING_ATTAIND;
					break;
					
				case STATUSWORD_HOMING_ATTAIND:
					statusword = STATUSWORD_HOMING_COMPLETED;
					break;
					
				case STATUSWORD_HOMING_COMPLETED:
					if ( !(CONTROLWORD_HOMING_START & controlword) )
					{
						statusword = STATUSWORD_HOMING_NOT_STARTED;
					}
					break;
					
				default:
					statusword &= STATUSWORD_HOMING_MASK;
					break;
				}
				
				statusword = ( 0 == controlword ) ? STATUSWORD_HOMING_NOT_STARTED : (statusword & ~STATUSWORD_HOMING_MASK) | statusword;
				pCiA402Axis->Objects.objStatusWord = statusword;
				break;
				
				/* velocity mode */
			case CYCLIC_SYNC_VELOCITY_MODE:
				/* execute velocity control */
				(p_motor_api->SpeedSet)(ecat_param_buffer.p_st_foc, s_digitdown_int32(pCiA402Axis->Objects.objTargetVelocity));
				break;
				/* torque mode */
			case CYCLIC_SYNC_TORQUE_MODE:
				break;
				/* other */
			default:
				/* do nothing (not supported) */
				break;
			}
			/* if drive @ stop state */
		}else{
			/*  motor mode inactive */
		}
	}
	/* Accept new mode of operation */
	pCiA402Axis->Objects.objModesOfOperationDisplay = pCiA402Axis->Objects.objModesOfOperation;
	return (retval);
}

/////////////////////////////////////////////////////////////////////////////////////////
/**
 \return    Internal limit flag status

 \brief     Check posision internal limit
*////////////////////////////////////////////////////////////////////////////////////////
BOOL s_chek_position_limit(TCiA402Axis *pCiA402Axis)
{
	BOOL retval;

	if((pCiA402Axis->Objects.objSoftwarePositionLimit.i32MaxLimit> pCiA402Axis->Objects.objPositionActualValue
		|| pCiA402Axis->Objects.objPositionActualValue > pCiA402Axis->Objects.objTargetPosition) &&
	   (pCiA402Axis->Objects.objSoftwarePositionLimit.i32MinLimit < pCiA402Axis->Objects.objPositionActualValue
		|| pCiA402Axis->Objects.objPositionActualValue < pCiA402Axis->Objects.objTargetPosition))
	{
		/* clear internal limit flag */
		pCiA402Axis->Objects.objStatusWord &= ~STATUSWORD_INTERNAL_LIMIT;
		retval = FALSE;
	}else{
		/* set internal limit flag */
		pCiA402Axis->Objects.objStatusWord |= STATUSWORD_INTERNAL_LIMIT;
		retval = TRUE;
	}
	return(retval);
}

/////////////////////////////////////////////////////////////////////////////////////////
/**
 \return    Number down one digit

 \brief     Number -> Number / 10 
*////////////////////////////////////////////////////////////////////////////////////////
REAL32 s_digitdown_int32(INT32 digit)
{
	REAL32 retval = 0;

	if(digit != 0)
	{
		retval = (REAL32)digit / 10;
	}
	return (retval);
}

/////////////////////////////////////////////////////////////////////////////////////////
/**
 \return    Number down one digit

 \brief     Number -> Number / 10 
*////////////////////////////////////////////////////////////////////////////////////////
REAL32 s_digitdown_uint32(UINT32 digit)
{
	REAL32 retval = 0;

	if(digit != 0)
	{
		retval = (REAL32)digit / 10;
	}
	return (retval);
}

/////////////////////////////////////////////////////////////////////////////////////////
/**
 \return    The Explicit Device ID of the EtherCAT slave

 \brief     Calculate the Explicit Device ID
*////////////////////////////////////////////////////////////////////////////////////////
UINT16 APPL_GetDeviceID(void)
{
#if defined(BSP_BOARD_COM_RX72M) || defined(BSP_BOARD_RSK_RX72M)
	UINT16 u16DipSw;

	u16DipSw = HW_GetDeviceID();
	return u16DipSw;
#else
    return 0x5;
#endif
}



/** @} */

