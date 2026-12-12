#pragma once
#include <stdint.h>
typedef struct __attribute__((packed)) {
    uint16_t sync;
    uint32_t sequence, t_ms;
    uint16_t dt_us, execution_us;
    int16_t gx, gy, gz, ax, ay, az;
    int32_t ticks_l, ticks_r;
    int16_t pwm_l, pwm_r;
    float pitch, gyro, v_l, v_r, x, v_cmd, theta_cmd, pwm_base, integral;
    uint16_t fault, dropped;
    uint8_t state, ready;
    uint8_t controller;
    uint8_t capture;
    float distance_limit;
    float x_ref, v_ref;
    uint32_t drive_epoch;
    uint16_t motion_flags;
    int16_t drive_direction;
    float psi_ref, w_ref;
    int16_t turn_direction;
    uint32_t drive_sequence, drive_rx_ms;
    uint16_t crc;
}
BalanceFrame;
#ifdef __cplusplus
static_assert(sizeof(BalanceFrame) == 122, "balance wire layout");
#else
_Static_assert(sizeof(BalanceFrame) == 122, "balance wire layout");
#endif
