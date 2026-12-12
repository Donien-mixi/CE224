#include "robot_fsm.h"
#include "bmi160.h"
#include "buzzer_led.h"
#include "encoder.h"
#include "esp32_comm.h"
#include "filter.h"
#include "motor.h"
#include "tim.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "balance_profile.h"
#include "balance_wire.h"
#include "phase1_catalog_control.h"
#include "balance_startup.h"
#include "balance_recovery.h"
#include "balance_governor.h"
#include "balance_motion.h"
#include "balance_turn.h"
#include "balance_interlock.h"
#include "balance_trim.h"
#include "phase2_motion_control.h"
#define BAL_FAULT_STOP      1
#define BAL_FAULT_HEARTBEAT 2
#define BAL_FAULT_ANGLE     4
#define BAL_FAULT_DISTANCE  8
#define BAL_FAULT_SPEED     16
#define BAL_FAULT_IMU       32
#define BAL_FAULT_DEADLINE  64
#define BAL_FAULT_CALIB     128
#define BAL_FAULT_CONFIG    256
#define BAL_FAULT_NONFINITE 512
static BalanceGovernor bal_governor;
float BalanceMotion_FilterHook(float old, float target, float rate, int wanted, float pitch, float gyro) {
    return BalanceGovernor_Step(&bal_governor, old, target, rate, wanted, pitch, gyro);
}
void BalanceMotion_AnchorHook(float *ref, float position, int wanted) {
    BalanceGovernor_Anchor(&bal_governor, ref, position, wanted);
}
int BalanceMotion_GovernorActive(void) {
    return 1;
}
static BalanceStartup bal_startup = {
    .budget = .30f,
    .angle_limit = 25.0f
};
static BalanceRecovery bal_recovery;
static BalanceMotion bal_motion;
static BalanceTurn bal_turn;
static uint32_t bal_last_cycle;
static uint16_t bal_still;
static const uint8_t bal_controller = BALANCE_DEFAULT_CONTROLLER;
static Robot_Data_t s_robot = {
    .state = ROBOT_STATE_INIT,
    .pitch = 0.0f,
    .gyro_rate = 0.0f,
    .x_actual = 0.0f,
    .x_target = 0.0f,
    .v_actual = 0.0f,
    .v_left = 0.0f,
    .v_right = 0.0f,
    .v_target = 0.0f,
    .steer_cmd = 0.0f,
    .pwm_left = 0,
    .pwm_right = 0,
    .batt_voltage = 0.0f,
    .loop_count = 0
};
static bool bal_config_ok;
static volatile bool bal_imu_failed;
static bool bal_max_envelope;
static BalanceInterlock bal_interlock;
static uint16_t TestCRC(const uint8_t *data, unsigned length) {
    uint16_t crc = 0xffff;
    while (length--) {
        crc ^= (uint16_t) * data++ << 8;
        for (unsigned i = 0; i < 8; i++)
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
    }
    return crc;
}
void Robot_Init(void) {
    BuzzerLED_Init();
    Motor_Init();
    Motor_Stop();
    Encoder_Init();
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    HAL_NVIC_SetPriority(SysTick_IRQn, 0, 0);
    HAL_NVIC_SetPriority(TIM4_IRQn, 1, 0);
    ESP32_Comm_Init();
    if (!BMI160_Init()) {
        bal_imu_failed = true;
        s_robot.state = ROBOT_STATE_EMERGENCY;
        LED_SetPattern(LED_PATTERN_ALARM);
        Buzzer_On();
        return;
    }
    s_robot.state = ROBOT_STATE_CALIBRATING;
    LED_SetPattern(LED_PATTERN_FAST_BLINK);
    Buzzer_BeepAsync(100);
    BMI160_Calibrate_Gyro(500);
    BMI160_Data_t init_imu;
    if (!BMI160_Read_All(&init_imu)) {
        s_robot.state = ROBOT_STATE_EMERGENCY;
        return;
    }
    bal_imu_failed = false;
    uint8_t cfg[6];
    bal_config_ok = BMI160_GetConfig(cfg) && cfg[1] == 0xd1 && cfg[2] == 0x28 && cfg[3] == 8 && cfg[4] == 0x28 && cfg[5] == 0;
    if (!bal_config_ok)
        s_robot.fault |= BAL_FAULT_CONFIG;
    float init_pitch = Filter_CalibratedRawPitch(init_imu.ax, init_imu.az);
    Filter_Init(init_pitch);
    bal_imu_failed = false;
    s_robot.state = ROBOT_STATE_STANDBY;
    LED_SetPattern(LED_PATTERN_SLOW_BLINK);
    Buzzer_BeepAsync(200);
    ESP32_Comm_FlushRx();
}
void Robot_ImuRecovery(void) {
    static uint32_t last_attempt;
    if (s_robot.state != ROBOT_STATE_EMERGENCY)
        return;
    if (!bal_imu_failed && !(s_robot.fault & (32U | 256U)))
        return;
    uint32_t now = HAL_GetTick();
    if ((uint32_t)(now - last_attempt) < 2000U)
        return;
    last_attempt = now;
    HAL_TIM_Base_Stop_IT(&htim4);
    bool ok = BMI160_Init();
    if (ok) {
        bal_imu_failed = false;
        s_robot.fault &= (uint16_t)~(32U | 256U);
        s_robot.fault |= BMI160_CalibrationOK() ? 0U : BAL_FAULT_CALIB;
        s_robot.ready = 0;
        s_robot.state = ROBOT_STATE_STANDBY;
        LED_SetPattern(LED_PATTERN_SLOW_BLINK);
    }
    __HAL_TIM_SET_COUNTER(&htim4, 0);
    HAL_TIM_Base_Start_IT(&htim4);
}
void Robot_RecalibrateIMU(void) {
    if (s_robot.state == ROBOT_STATE_BALANCING || s_robot.state == ROBOT_STATE_BENCH_TEST)
        return;
    HAL_TIM_Base_Stop_IT(&htim4);
    ESP32_Command_t *cmd = ESP32_Comm_GetCommand();
    cmd->arm_request = cmd->trigger_calib = 0;
    cmd->drive_epoch = cmd->drive_word = cmd->drive_rx_ms = 0;
    cmd->drive_speed_preset = 0;
    cmd->drive_turn = 0;
    s_robot.ready = s_robot.motion_ready = 0;
    bal_still = 0;
    bal_last_cycle = 0;
    BalanceGovernor_Reset(&bal_governor);
    BalanceMotion_Clear(&bal_motion);
    BalanceTurn_Clear(&bal_turn);
    BalanceRecovery_Clear(&bal_recovery);
    BalanceStartup_Stop(&bal_startup);
    Motor_Stop();
    s_robot.pwm_left = 0;
    s_robot.pwm_right = 0;
    s_robot.state = ROBOT_STATE_CALIBRATING;
    LED_SetPattern(LED_PATTERN_FAST_BLINK);
    Buzzer_BeepAsync(100);
    if ((bal_imu_failed || (s_robot.fault & (32U | 256U))) && !BMI160_Init()) {
        bal_imu_failed = true;
        s_robot.fault |= BAL_FAULT_IMU;
        s_robot.state = ROBOT_STATE_EMERGENCY;
        LED_SetPattern(LED_PATTERN_ALARM);
        Buzzer_On();
        __HAL_TIM_SET_COUNTER(&htim4, 0);
        HAL_TIM_Base_Start_IT(&htim4);
        return;
    }
    BMI160_Calibrate_Gyro(500);
    BMI160_Data_t imu;
    if (!BMI160_Read_All(&imu)) {
        bal_imu_failed = true;
        s_robot.state = ROBOT_STATE_EMERGENCY;
        LED_SetPattern(LED_PATTERN_ALARM);
        Buzzer_On();
        s_robot.fault |= BAL_FAULT_IMU;
        s_robot.ready = 0;
        __HAL_TIM_SET_COUNTER(&htim4, 0);
        HAL_TIM_Base_Start_IT(&htim4);
        return;
    }
    uint8_t cfg[6];
    bal_config_ok = BMI160_GetConfig(cfg) && cfg[1] == 0xd1 && cfg[2] == 0x28 && cfg[3] == 8 && cfg[4] == 0x28 && cfg[5] == 0;
    s_robot.fault = (bal_config_ok ? 0 : 256) | (BMI160_CalibrationOK() ? 0 : 128);
    Filter_Init(Filter_CalibratedRawPitch(imu.ax, imu.az));
    Encoder_Reset();
    bal_imu_failed = false;
    s_robot.state = ROBOT_STATE_STANDBY;
    LED_SetPattern(LED_PATTERN_SLOW_BLINK);
    Buzzer_BeepAsync(200);
    __HAL_TIM_SET_COUNTER(&htim4, 0);
    HAL_TIM_Base_Start_IT(&htim4);
}
#define BAL_QUEUE 32
static BalanceFrame bal_queue[BAL_QUEUE];
static volatile uint8_t bal_head, bal_tail;
static uint32_t bal_seq, bal_meta_ms;
static uint16_t bal_drops;
static uint8_t pulse_wheel;
static float bal_catalog[CAT_N + 3];
static uint32_t bal_armed_ms;
static void BalanceStop(uint16_t reason) {
    bal_max_envelope = false;
    BalanceInterlock_Clear(&bal_interlock);
    BalanceStartup_Stop(&bal_startup);
    BalanceRecovery_Clear(&bal_recovery);
    BalanceGovernor_ResetKeepEquilibrium(&bal_governor);
    BalanceMotion_Clear(&bal_motion);
    BalanceTurn_Clear(&bal_turn);
    s_robot.motion_ready = 0;
    ESP32_Command_t *motion_command = ESP32_Comm_GetCommand();
    motion_command->drive_epoch = motion_command->drive_word = motion_command->drive_rx_ms = 0;
    motion_command->drive_speed_preset = 0;
    motion_command->drive_turn = 0;
    s_robot.fault |= reason;
    s_robot.state = ROBOT_STATE_FALLEN;
    pulse_wheel = 0;
    Motor_Stop();
    s_robot.pwm_left = s_robot.pwm_right = 0;
    s_robot.v_control = s_robot.theta_control = s_robot.pwm_base = 0;
    cat_reset(bal_catalog, 0);
    bal_still = 0;
}
void Robot_BalanceService(void) {
    if (bal_tail != bal_head) {
        if (ESP32_Comm_SendBytes(&bal_queue[bal_tail], sizeof(BalanceFrame))) {
            __DMB();
            bal_tail = (bal_tail + 1) % BAL_QUEUE;
        }
        return;
    }
    if (HAL_GetTick() - bal_meta_ms >= 1000) {
        float bias[3];
        BMI160_GetBias(bias);
        char meta[256];
        uint32_t health[4];
        BMI160_GetHealth(health);
        uint8_t profile = bal_controller;
        float gains[5];
        for (unsigned i = 0; i < 5; i++)
            gains[i] = i < 4 ? CAT_K[i] : CAT_PARAM[11];
        int n = snprintf(meta, sizeof(meta), "$BINFO,%s,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%d,%d,%d,%d,%.6f,%.6f,%.6f,%.9f,1,%u,%.3f,%.1f,%lu,%lu,%lu,%lu,%.3f,%u\r\n", BALANCE_BUILD, gains[0], gains[1], gains[2], gains[3], gains[4], BALANCE_PPR, BALANCE_DB_L_POS, BALANCE_DB_L_NEG, BALANCE_DB_R_POS, BALANCE_DB_R_NEG, bias[0], bias[1], bias[2], BALANCE_RAW_ZERO_DEG, profile, COMP_FILTER_ALPHA_R12, BALANCE_ARM_ANGLE_FOR(profile), (unsigned long)health[0], (unsigned long)health[1], (unsigned long)health[2], (unsigned long)health[3], bal_governor.equilibrium, (unsigned)bal_governor.equilibrium_ready);
        if (n > 0 && n < (int)sizeof(meta) && ESP32_Comm_SendBytes(meta, n))
            bal_meta_ms = HAL_GetTick();
    }
}
static float BalanceTurn_Yaw(void) {
    int32_t l, r;
    Encoder_GetHardwareTicks(&l, &r);
    return (-(float)r - (float)l)
         * METERS_PER_TICK / CAT_PARAM[0];
}
typedef struct {
    uint32_t begin;
    uint32_t spacing;
    ESP32_Command_t *cmd;
    BMI160_Data_t imu;
    bool valid;
    float norm;
    bool finite;
    bool just_armed;
    uint32_t execution;
}
RobotTick;
static RobotTick bal_tick;
static void robot_tick_start(void) {
    RobotTick *t = &bal_tick;
    t->begin = DWT->CYCCNT;
    t->spacing = bal_last_cycle ? (uint32_t)(t->begin - bal_last_cycle) / (SystemCoreClock / 1000000U) : 5000;
    bal_last_cycle = t->begin;
    s_robot.loop_count++;
    t->cmd = ESP32_Comm_GetCommand();
}
static void robot_read_inputs(void) {
    RobotTick *t = &bal_tick;
    t->imu = (BMI160_Data_t){0};
    t->valid = !bal_imu_failed && BMI160_Read_All(&t->imu);
    if (!t->valid) {
        bal_imu_failed = true;
        BalanceStop(BAL_FAULT_IMU);
        s_robot.state = ROBOT_STATE_EMERGENCY;
    } else {
        s_robot.pitch = Filter_Complementary_Update(t->imu.gy, t->imu.ax, t->imu.az, 0.005f);
        s_robot.gyro_rate = PITCH_GYRO_SIGN * t->imu.gy;
        Encoder_Update(0.005f);
        s_robot.v_left = Encoder_GetLeftVelocity();
        s_robot.v_right = Encoder_GetRightVelocity();
        s_robot.v_actual = Encoder_GetAverageVelocity();
        int32_t ticks_l, ticks_r;
        Encoder_GetHardwareTicks(&ticks_l, &ticks_r);
        s_robot.x_actual = .5f * ((float)ticks_l - (float)ticks_r) * METERS_PER_TICK;
    }
}
static void robot_check_safe_state(void) {
    RobotTick *t = &bal_tick;
    s_robot.v_target = s_robot.steer_cmd = 0;
    if (t->cmd->emergency_stop) {
        t->cmd->emergency_stop = 0;
        t->cmd->arm_request = 0;
        BalanceStop(BAL_FAULT_STOP);
    }
    if (!BMI160_CalibrationOK()) {
        s_robot.fault |= BAL_FAULT_CALIB;
        bal_still = 0;
    }
    t->norm = t->imu.ax * t->imu.ax + t->imu.ay * t->imu.ay + t->imu.az * t->imu.az;
    t->finite = isfinite(s_robot.pitch) && isfinite(s_robot.gyro_rate) && isfinite(s_robot.v_actual) && isfinite(s_robot.x_actual);
    if (!t->finite)
        BalanceStop(BAL_FAULT_NONFINITE);
}
static void robot_update_arm_gate(void) {
    RobotTick *t = &bal_tick;
    if (t->valid && t->finite && BMI160_CalibrationOK() && bal_config_ok && s_robot.state != ROBOT_STATE_EMERGENCY && fabsf(s_robot.pitch) <= BALANCE_ARM_ANGLE_FOR(bal_controller) && fabsf(t->imu.gx) < BALANCE_ARM_GYRO && fabsf(t->imu.gy) < BALANCE_ARM_GYRO && fabsf(t->imu.gz) < BALANCE_ARM_GYRO && fabsf(s_robot.v_left) < BALANCE_ARM_WHEEL_SPEED && fabsf(s_robot.v_right) < BALANCE_ARM_WHEEL_SPEED && t->norm > .72f && t->norm < 1.32f && t->spacing >= 4000 && t->spacing <= 6000) {
        if (bal_still < BALANCE_ARM_STILL_CYCLES)
            bal_still++;
    } else
         bal_still = 0;
    s_robot.ready = bal_still >= BALANCE_ARM_STILL_CYCLES;
}
static void robot_handle_arm(void) {
    RobotTick *t = &bal_tick;
    t->just_armed = false;
    if (t->cmd->arm_request) {
        t->cmd->arm_request = 0;
        if (s_robot.ready && t->cmd->arm_profile == bal_controller && s_robot.state != ROBOT_STATE_BALANCING && s_robot.state != ROBOT_STATE_BENCH_TEST) {
            Encoder_Reset();
            s_robot.x_actual = s_robot.x_target = 0;
            cat_reset(bal_catalog, s_robot.pitch * DEG_TO_RAD);
            bal_armed_ms = HAL_GetTick();
            bal_max_envelope = false;
            BalanceInterlock_Clear(&bal_interlock);
            BalanceStartup_Begin(&bal_startup, bal_controller, s_robot.pitch, bal_armed_ms);
            BalanceRecovery_Clear(&bal_recovery);
            BalanceGovernor_ResetKeepEquilibrium(&bal_governor);
            BalanceMotion_Clear(&bal_motion);
            BalanceTurn_Clear(&bal_turn);
            s_robot.motion_ready = 0;
            t->cmd->drive_word = t->cmd->drive_rx_ms = 0;
            t->cmd->drive_epoch = t->cmd->arm_drive_epoch;
            t->cmd->drive_speed_preset = 0;
            t->cmd->drive_turn = 0;
            s_robot.v_actual = s_robot.v_left = s_robot.v_right = 0;
            s_robot.fault = 0;
            s_robot.state = ROBOT_STATE_BALANCING;
            t->just_armed = true;
        }
    }
}
static void robot_run_veto_chain(void) {
    RobotTick *t = &bal_tick;
    if (HAL_GetTick() - t->cmd->last_cmd_time > BALANCE_HEARTBEAT_MS) {
        BalanceStop(BAL_FAULT_HEARTBEAT);
        return;
    }
    uint16_t impact_fault = BalanceMotion_Impact(&bal_motion, !bal_startup.active && !t->just_armed, s_robot.gyro_rate, t->norm);
    if (impact_fault) {
        BalanceStop(impact_fault);
        return;
    }
    uint16_t startup_fault = BalanceStartup_Update(&bal_startup, s_robot.pitch, s_robot.gyro_rate, s_robot.v_actual, HAL_GetTick());
    if (startup_fault) {
        BalanceStop(startup_fault);
        return;
    }
    BalanceRecovery_Impact(&bal_recovery, !bal_startup.active && !t->just_armed, bal_motion.used, s_robot.gyro_rate, t->norm, s_robot.x_actual - bal_motion.x_ref, bal_startup.budget, HAL_GetTick());
    BalanceRecovery_OverSpeed(&bal_recovery, !bal_startup.active && !t->just_armed, s_robot.v_actual, bal_motion.v_ref, s_robot.x_actual - bal_motion.x_ref, bal_startup.budget, bal_max_envelope ? 1.12f : BalanceStartup_SpeedLimit(&bal_startup), HAL_GetTick());
    uint16_t recovery_fault = BalanceRecovery_UpdateMode(&bal_recovery, s_robot.state == ROBOT_STATE_BALANCING && !bal_startup.active && !t->just_armed, s_robot.pitch, s_robot.gyro_rate, s_robot.v_actual - bal_motion.v_ref, s_robot.x_actual - bal_motion.x_ref, bal_startup.budget, HAL_GetTick(), BalanceMotion8_Maneuver(&bal_motion, &bal_turn, HAL_GetTick()));
    if (recovery_fault) {
        BalanceStop(recovery_fault);
        return;
    }
    if (t->cmd->drive_speed_preset == 2 && !bal_startup.active && !t->just_armed)
        bal_max_envelope = true;
    if (t->cmd->drive_speed_preset != 2 && fabsf(s_robot.v_actual) < .76f && fabsf(bal_motion.v_ref) < .73f)
        bal_max_envelope = false;
    bal_motion.speed_preset = t->cmd->drive_speed_preset;
    bal_motion.turn_sharp = t->cmd->drive_turn_sharp != 0;
    BalanceGovernor_Observe(&bal_governor, s_robot.pwm_left, s_robot.pwm_right, s_robot.v_actual);
    BalanceGovernor_ObserveRest(&bal_governor, !bal_startup.active && !bal_recovery.active && !(t->cmd->drive_word & 3U) && !t->cmd->drive_turn && !bal_motion.braking && !bal_turn.braking && !bal_motion.cancel_flags && fabsf(bal_motion.v_ref) < .01f && fabsf(bal_turn.w_ref) < .01f && t->norm > .72f && t->norm < 1.32f, s_robot.pitch, s_robot.gyro_rate, s_robot.v_actual, (s_robot.v_right - s_robot.v_left) / CAT_PARAM[0]);
    int8_t previous_turn = bal_turn.requested;
    bal_turn.lean_ref = bal_governor.equilibrium_ready ? bal_governor.equilibrium : 0.0f;
    BalanceTurn_headroom(BalanceTurn_headroom_next(fmaxf(fabsf((float)s_robot.pwm_left), fabsf((float)s_robot.pwm_right)) / 2499.0f, t->cmd->drive_turn != 0));
    BalanceMotion_maxhead(BalanceMotion_maxhead_next(fmaxf(fabsf((float)s_robot.pwm_left), fabsf((float)s_robot.pwm_right)) / 2499.0f, t->cmd->drive_turn == 0 && t->cmd->drive_speed_preset == 2 && fabsf(bal_motion.v_ref) > .80f));
    unsigned drive_mode = BalanceRecovery_DriveMode(&bal_recovery, !bal_startup.active && !t->just_armed, s_robot.pitch, s_robot.gyro_rate, s_robot.v_actual, bal_motion.v_ref);
    if (!BalanceMotion8_Update(&bal_motion, &bal_turn, drive_mode, t->cmd->drive_word, t->cmd->drive_turn, s_robot.x_actual, s_robot.pitch, s_robot.gyro_rate, s_robot.v_actual, BalanceTurn_Yaw(), (s_robot.v_right - s_robot.v_left) / CAT_PARAM[0], HAL_GetTick())) {
        BalanceStop(BAL_FAULT_NONFINITE);
        return;
    }
    if (bal_governor.limited)
        bal_motion.flags |= 16384U;
    if (previous_turn * bal_turn.requested < 0)
        bal_catalog[CAT_N] = 0;
    bal_motion.flags |= (t->cmd->drive_speed_preset == 2 ? 4096U : 0U) | (bal_max_envelope ? 8192U : 0U);
    s_robot.motion_ready = (bal_motion.flags & 1U) != 0;
    s_robot.x_target = bal_motion.x_ref;
    s_robot.v_target = bal_motion.v_ref;
    uint16_t motion_fault = BalanceMotion_Fault(&bal_motion, s_robot.x_actual, HAL_GetTick());
    if (motion_fault) {
        BalanceStop(motion_fault);
        return;
    }
    if (fabsf(s_robot.pitch) > BalanceRecovery_Angle(&bal_recovery, bal_startup.angle_limit)) {
        BalanceStop(BAL_FAULT_ANGLE);
        return;
    }
    if (fabsf(s_robot.x_actual - bal_motion.x_ref) > BalanceRecovery_Distance(&bal_recovery, bal_startup.budget)) {
        BalanceStop(BAL_FAULT_DISTANCE);
        return;
    }
    float speed_ceiling = bal_max_envelope ? 1.12f : BalanceRecovery_Speed(&bal_recovery, BalanceStartup_SpeedLimit(&bal_startup));
    if (BalanceInterlock_Step(&bal_interlock, s_robot.v_actual, s_robot.v_left, s_robot.v_right, speed_ceiling, bal_motion.v_ref, bal_max_envelope)) {
        BalanceStop(BAL_FAULT_SPEED);
        return;
    }
    if (t->spacing < 4000 || t->spacing > 6000)
        BalanceStop(BAL_FAULT_DEADLINE);
}
static void robot_apply_balance_law(void) {
    RobotTick *t = &bal_tick;
    if (s_robot.state == ROBOT_STATE_BALANCING && bal_controller == BALANCE_CONTROLLER_R12) {
        int32_t ticks_l, ticks_r;
        Encoder_GetHardwareTicks(&ticks_l, &ticks_r);
        float input[7] = {
            s_robot.pitch * DEG_TO_RAD,
            s_robot.gyro_rate * DEG_TO_RAD,
            PITCH_ACC_SIGN * Filter_CalibratedRawPitch(t->imu.ax, t->imu.az) * DEG_TO_RAD,
            .5f * ((float)ticks_l - (float)ticks_r) * METERS_PER_TICK,
            s_robot.v_left,
            s_robot.v_right,
            (-(float)ticks_r - (float)ticks_l) * METERS_PER_TICK
        };
        float output[4];
        if (!motion_cat_step8_mode(input, bal_catalog, output, bal_motion.x_ref, bal_motion.v_ref, bal_turn.psi_ref, bal_turn.w_ref, bal_turn.rate_mode))
            BalanceStop(BAL_FAULT_NONFINITE);
        else  if (t->just_armed) {
            bal_catalog[CAT_N] = bal_catalog[CAT_N + 2] = 0;
            Motor_Stop();
            s_robot.pwm_left = s_robot.pwm_right = 0;
            s_robot.pwm_base = 0;
            s_robot.v_control = bal_catalog[1];
            s_robot.theta_control = bal_catalog[2] * RAD_TO_DEG;
        } else {
            float pwm_l = BalanceTrim_Left(output[0], BALANCE_TRIM_LEFT_PWM, (float)MOTOR_MAX_PWM);
            s_robot.pwm_left = (int16_t)pwm_l;
            s_robot.pwm_right = (int16_t)output[1];
            s_robot.pwm_base = .5f * (pwm_l + output[1]);
            s_robot.v_control = bal_catalog[1];
            s_robot.theta_control = bal_catalog[2] * RAD_TO_DEG;
            Motor_SetDuty(s_robot.pwm_left, s_robot.pwm_right);
        }
    } else {
        Motor_Stop();
        s_robot.pwm_left = s_robot.pwm_right = 0;
        s_robot.v_control = s_robot.theta_control = s_robot.pwm_base = 0;
    }
}
static void robot_check_deadline(void) {
    RobotTick *t = &bal_tick;
    t->execution = (uint32_t)(DWT->CYCCNT - t->begin) / (SystemCoreClock / 1000000U);
    if (t->execution > 4000 && (s_robot.state == ROBOT_STATE_BALANCING || s_robot.state == ROBOT_STATE_BENCH_TEST))
        BalanceStop(BAL_FAULT_DEADLINE);
}
static void robot_emit_telemetry(void) {
    RobotTick *t = &bal_tick;
    if (s_robot.loop_count % 4 == 0) {
        BalanceFrame f = {0};
        BMI160_RawData_t raw;
        BMI160_GetLastRaw(&raw);
        f.sync = 0x60a5;
        f.sequence = bal_seq++;
        f.t_ms = HAL_GetTick();
        f.dt_us = t->spacing > 65535 ? 65535 : t->spacing;
        f.execution_us = t->execution > 65535 ? 65535 : t->execution;
        f.gx = raw.gx_raw;
        f.gy = raw.gy_raw;
        f.gz = raw.gz_raw;
        f.ax = raw.ax_raw;
        f.ay = raw.ay_raw;
        f.az = raw.az_raw;
        int32_t raw_l, raw_r;
        Encoder_GetHardwareTicks(&raw_l, &raw_r);
        f.ticks_l = raw_l;
        f.ticks_r = raw_r;
        f.pwm_l = s_robot.pwm_left;
        f.pwm_r = s_robot.pwm_right;
        f.pitch = s_robot.pitch;
        f.gyro = s_robot.gyro_rate;
        f.v_l = s_robot.v_left;
        f.v_r = s_robot.v_right;
        f.x = s_robot.x_actual;
        f.v_cmd = s_robot.v_control;
        f.theta_cmd = s_robot.theta_control;
        f.pwm_base = s_robot.pwm_base;
        f.integral = bal_catalog[CAT_N];
        f.controller = bal_controller;
        f.capture = bal_startup.active ? 1U : (bal_recovery.active ? 2U : 0U);
        f.distance_limit = BalanceRecovery_Distance(&bal_recovery, bal_startup.budget);
        f.fault = s_robot.fault;
        f.x_ref = bal_motion.x_ref;
        f.v_ref = bal_motion.v_ref;
        f.drive_epoch = t->cmd->drive_epoch;
        f.motion_flags = bal_motion.flags;
        f.drive_direction = bal_motion.requested;
        f.drive_sequence = t->cmd->drive_word >> 2;
        f.drive_rx_ms = t->cmd->drive_rx_ms;
        f.psi_ref = bal_turn.psi_ref;
        f.w_ref = bal_turn.w_ref;
        f.turn_direction = bal_turn.requested;
        f.state = s_robot.state;
        f.ready = s_robot.ready;
        f.dropped = bal_drops;
        f.crc = TestCRC((uint8_t * ) & f, sizeof(f) - 2);
        uint8_t next = (bal_head + 1) % BAL_QUEUE;
        if (next == bal_tail) {
            if (bal_drops < 65535)
                bal_drops++;
        } else {
            bal_queue[bal_head] = f;
            __DMB();
            bal_head = next;
        }
    }
}
void Robot_ControlLoop_200Hz(void) {
    robot_tick_start();
    ESP32_Comm_Process();
    robot_read_inputs();
    robot_check_safe_state();
    robot_update_arm_gate();
    robot_handle_arm();
    if (s_robot.state == ROBOT_STATE_BALANCING)
        robot_run_veto_chain();
    robot_apply_balance_law();
    robot_check_deadline();
    robot_emit_telemetry();
}
Robot_Data_t *Robot_GetData(void) {
    return & s_robot;
}
