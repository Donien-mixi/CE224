#ifndef __FILTER_H__
#define __FILTER_H__
#ifdef __cplusplus
extern "C" {
#endif
#include <math.h>
#include <stdint.h>
#define RAD_TO_DEG          57.295779513f
#define DEG_TO_RAD          0.0174532925f
#define COMP_FILTER_ALPHA_R7 0.98f
#define COMP_FILTER_ALPHA_R12 0.998f
#define PITCH_ACC_SIGN      (-1.0f)
#define PITCH_GYRO_SIGN     (1.0f)
    void Filter_Init(float initial_angle);
    float Filter_CalibratedRawPitch(float raw_x, float raw_z);
    float Filter_Complementary_Update(float gyro_rate, float acc_x, float acc_z, float dt);
    float Filter_GetAngle(void);
#ifdef __cplusplus
}
#endif
#endif
