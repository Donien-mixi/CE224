/**
  ******************************************************************************
  * @file    robot_fsm.h
  * @brief   Máy trạng thái hữu hạn FSM và vòng điều khiển trung tâm 200Hz
  ******************************************************************************
  */

#ifndef __ROBOT_FSM_H__
#define __ROBOT_FSM_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>
#include <stdbool.h>

/* Các trạng thái hoạt động của xe cân bằng */
typedef enum {
    ROBOT_STATE_INIT = 0,       // Khởi tạo phần cứng
    ROBOT_STATE_CALIBRATING,    // Lấy 500 mẫu hiệu chuẩn Gyro tĩnh
    ROBOT_STATE_STANDBY,        // Chờ lệnh ARM: |pitch| ≤ 60°, gyro ≤ 6 °/s, bánh < 0,05 m/s, đứng yên 200 ms
    ROBOT_STATE_BALANCING,      // Đang giữ thăng bằng và nhận $MOVE8; cắt khi |pitch| > 25°
    ROBOT_STATE_RACING,         // Giá trị lịch sử (4): firmware hiện không gán, phải giữ số để khung log không đổi
    ROBOT_STATE_FALLEN,         // Xe bị ngã (|pitch| > 25°, BALANCE_STOP_ANGLE) -> cắt PWM
    ROBOT_STATE_EMERGENCY,      // Lỗi khẩn cấp (I2C đứt, mất cảm biến, nhịp > 4 ms)
    ROBOT_STATE_BENCH_TEST = 7  // Giá trị lịch sử (7): chế độ quay động cơ trên bàn đã bỏ, firmware không còn gán
} Robot_State_t;
#define ROBOT_STATE_DIAGNOSTIC ((Robot_State_t)8)
#define ROBOT_STATE_TEST_DONE ((Robot_State_t)9)
#define ROBOT_STATE_TEST_ABORTED ((Robot_State_t)10)

/* Cấu trúc dữ liệu trạng thái toàn cục của robot */
typedef struct {
    Robot_State_t state;
    float   pitch;              // Góc nghiêng Pitch hiện tại (độ)
    float   gyro_rate;          // Vận tốc góc Pitch (deg/s)
    float   x_actual;           // Vị trí thực tế tịnh tiến (m)
    float   x_target;           // Vị trí đặt mục tiêu (m)
    float   v_actual;           // Vận tốc tịnh tiến thực tế trung bình (m/s)
    float   v_left;             // Vận tốc thực tế bánh trái (m/s)
    float   v_right;            // Vận tốc thực tế bánh phải (m/s)
    float   v_target;           // Vận tốc đặt (m/s)
    float   steer_cmd;          // Lực rẽ
    int16_t pwm_left;           // PWM bánh trái (-2499 đến +2499)
    int16_t pwm_right;          // PWM bánh phải (-2499 đến +2499)
    uint16_t fault;
    uint8_t ready;
    float v_control, theta_control, pwm_base;
    float   batt_voltage;       // Điện áp pin ước tính hoặc đo qua ADC (V)
    uint32_t loop_count;        // Đếm chu kỳ 200Hz
    uint8_t motion_ready;
} Robot_Data_t;

/**
  * @brief  Khởi tạo toàn bộ hệ thống robot, cảm biến, thuật toán
  */
void Robot_Init(void);
void Robot_BalanceService(void);

/**
  * @brief  Hiệu chuẩn lại Gyro Bias + khởi tạo lại bộ lọc khi nhận lệnh $CALIB
  *         (chạy trong vòng lặp chính, tạm dừng ngắt TIM4 để tránh xung đột I2C)
  */
void Robot_RecalibrateIMU(void);
void Robot_ImuRecovery(void);

/**
  * @brief  Vòng lặp điều khiển thời gian thực 200Hz (gọi trong ngắt TIM4 5ms)
  */
void Robot_ControlLoop_200Hz(void);

/**
  * @brief  Lấy con trỏ cấu trúc dữ liệu của robot
  */
Robot_Data_t* Robot_GetData(void);

#ifdef __cplusplus
}
#endif

#endif /* __ROBOT_FSM_H__ */
