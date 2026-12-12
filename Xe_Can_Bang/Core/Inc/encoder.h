#ifndef __ENCODER_H__
#define __ENCODER_H__
#ifdef __cplusplus
extern "C" {
#endif
#include "main.h"
#include "tim.h"
#include <stdint.h>
#include "balance_profile.h"
#define ENCODER_PPR                 BALANCE_PPR
#define WHEEL_DIAMETER_M            0.065f
#define WHEEL_CIRCUMFERENCE_M       0.204203522f
#define METERS_PER_TICK             (WHEEL_CIRCUMFERENCE_M / ENCODER_PPR)
#define ENCODER_LPF_BETA            0.75f
    typedef struct {
        int32_t total_ticks;
        int16_t delta_ticks;
        float velocity_raw;
        float velocity_filtered;
    }
    Encoder_Data_t;
    void Encoder_Init(void);
    void Encoder_Update(float dt);
    float Encoder_GetLeftVelocity(void);
    float Encoder_GetRightVelocity(void);
    float Encoder_GetAverageVelocity(void);
    void Encoder_GetHardwareTicks(int32_t *left, int32_t *right);
    void Encoder_Reset(void);
#ifdef __cplusplus
}
#endif
#endif
