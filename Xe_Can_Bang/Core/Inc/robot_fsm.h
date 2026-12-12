#ifndef __ROBOT_FSM_H__
#define __ROBOT_FSM_H__
#ifdef __cplusplus
extern "C" {
#endif
#include "main.h"
#include <stdint.h>
#include <stdbool.h>
    typedef enum {
        ROBOT_STATE_INIT = 0,
        ROBOT_STATE_CALIBRATING,
        ROBOT_STATE_STANDBY,
        ROBOT_STATE_BALANCING,
        ROBOT_STATE_RACING,
        ROBOT_STATE_FALLEN,
        ROBOT_STATE_EMERGENCY,
        ROBOT_STATE_BENCH_TEST = 7
    }
    Robot_State_t;
#define ROBOT_STATE_DIAGNOSTIC ((Robot_State_t)8)
#define ROBOT_STATE_TEST_DONE ((Robot_State_t)9)
#define ROBOT_STATE_TEST_ABORTED ((Robot_State_t)10)
    typedef struct {
        Robot_State_t state;
        float pitch;
        float gyro_rate;
        float x_actual;
        float x_target;
        float v_actual;
        float v_left;
        float v_right;
        float v_target;
        float steer_cmd;
        int16_t pwm_left;
        int16_t pwm_right;
        uint16_t fault;
        uint8_t ready;
        float v_control, theta_control, pwm_base;
        float batt_voltage;
        uint32_t loop_count;
        uint8_t motion_ready;
    }
    Robot_Data_t;
    void Robot_Init(void);
    void Robot_BalanceService(void);
    void Robot_RecalibrateIMU(void);
    void Robot_ImuRecovery(void);
    void Robot_ControlLoop_200Hz(void);
    Robot_Data_t *Robot_GetData(void);
#ifdef __cplusplus
}
#endif
#endif
