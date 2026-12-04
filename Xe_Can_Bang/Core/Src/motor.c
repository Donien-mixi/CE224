/**
  ******************************************************************************
  * @file    motor.c
  * @brief   Hiện thực hóa Driver điều khiển Dual A4950 cho 2 Động cơ GA25.
  ******************************************************************************
  */

#include "motor.h"
#include "buzzer_led.h"
#include "esp32_comm.h"
#include <stdio.h>

void Motor_Init(void)
{
    // Khởi động phát xung PWM cho cả 4 kênh của Timer 1
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1); // PA8  - Motor Trái (AIN1)
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2); // PA9  - Motor Trái (AIN2)
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3); // PA10 - Motor Phải (BIN1)
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_4); // PA11 - Motor Phải (BIN2)

    // Đảm bảo Main Output Enable và Counter của Advanced Timer 1 luôn được kích hoạt
    __HAL_TIM_MOE_ENABLE(&htim1);
    __HAL_TIM_ENABLE(&htim1);

    // Khởi tạo trạng thái dừng an toàn ban đầu
    Motor_Stop();
}

void Motor_SetDuty(int16_t pwm_left, int16_t pwm_right)
{
    // 1. Giới hạn dải công suất đầu vào trong ngưỡng [-MOTOR_MAX_PWM, +MOTOR_MAX_PWM]
    if (pwm_left > MOTOR_MAX_PWM)   pwm_left = MOTOR_MAX_PWM;
    if (pwm_left < -MOTOR_MAX_PWM)  pwm_left = -MOTOR_MAX_PWM;

    if (pwm_right > MOTOR_MAX_PWM)  pwm_right = MOTOR_MAX_PWM;
    if (pwm_right < -MOTOR_MAX_PWM) pwm_right = -MOTOR_MAX_PWM;

    // 2. Điều khiển Động cơ Trái (Kênh 1 & Kênh 2 - Thực sự dùng Slow Decay)
    if (pwm_left > 0)
    {
        // Quay tiến Slow Decay: IN1 = 1 (2499), IN2 = PWM đảo
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, MOTOR_MAX_PWM);
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, MOTOR_MAX_PWM - (uint16_t)pwm_left);
    }
    else if (pwm_left < 0)
    {
        // Quay lùi Slow Decay: IN1 = PWM đảo, IN2 = 1 (2499)
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, MOTOR_MAX_PWM - (uint16_t)(-pwm_left));
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, MOTOR_MAX_PWM);
    }
    else
    {
        // Phanh (Brake) - Slow Decay: Cả 2 chân giữ mức 1
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, MOTOR_MAX_PWM);
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, MOTOR_MAX_PWM);
    }

    // 3. Điều khiển Động cơ Phải (Kênh 3 & Kênh 4 - Thực sự dùng Slow Decay)
    if (pwm_right > 0)
    {
        // Quay tiến Slow Decay: IN3 = 1, IN4 = PWM đảo
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, MOTOR_MAX_PWM);
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, MOTOR_MAX_PWM - (uint16_t)pwm_right);
    }
    else if (pwm_right < 0)
    {
        // Quay lùi Slow Decay: IN3 = PWM đảo, IN4 = 1
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, MOTOR_MAX_PWM - (uint16_t)(-pwm_right));
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, MOTOR_MAX_PWM);
    }
    else
    {
        // Phanh (Brake) - Slow Decay: Cả 2 chân giữ mức 1
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, MOTOR_MAX_PWM);
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, MOTOR_MAX_PWM);
    }
}

void Motor_Stop(void)
{
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, MOTOR_MAX_PWM);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, MOTOR_MAX_PWM);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, MOTOR_MAX_PWM);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, MOTOR_MAX_PWM);
}

void Motor_Brake(void)
{
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, MOTOR_MAX_PWM);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, MOTOR_MAX_PWM);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, MOTOR_MAX_PWM);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, MOTOR_MAX_PWM);
}
