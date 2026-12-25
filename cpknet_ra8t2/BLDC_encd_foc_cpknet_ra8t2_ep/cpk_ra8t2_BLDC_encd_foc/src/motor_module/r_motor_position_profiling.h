/*
 * r_motor_position_profiling.h
 *
 *  Created on: Sep 26, 2025
 *      Author: a5142586
 */

#ifndef MOTOR_MODULE_R_MOTOR_POSITION_PROFILING_H_
#define MOTOR_MODULE_R_MOTOR_POSITION_PROFILING_H_

/***********************************************************************************************************************
* Macro definitions
***********************************************************************************************************************/
/* Position profile initial parameters */
#define     POSITION_PROFILE_ACCEL_TIME             (0.3f)    /* Default acceleration time[s] of speed  */

/* Position profiling mode */
#define     POSITION_PROFILE_MODE_TRIANGLE          (0)       /* Triangle position profile mode */
#define     POSITION_PROFILE_MODE_TRAPEZOIDAL       (1)       /* Trapezoidal position profile mode */

/* Position profile status */
#define     POSITION_PROFILE_STATE_STEADY           (0)       /* Steady state     : idle, waiting for route setting */
#define     POSITION_PROFILE_STATE_TRANSITION       (1)       /* Transition state : generating position command */


#endif /* MOTOR_MODULE_POSITION_RX_R_MOTOR_POSITION_PROFILING_H_ */
