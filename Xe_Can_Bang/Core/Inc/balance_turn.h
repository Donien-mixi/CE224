#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include "balance_motion.h"
typedef struct {
    float psi_ref, w_ref;
    float lean_ref;
    int8_t requested;
    bool used, release_required;
    uint16_t blocked_ticks, quiet;
    bool braking;
    uint16_t stop_ticks;
    uint8_t rate_mode;
    int8_t hold_sign;
    uint16_t hold_ticks;
}
BalanceTurn;
static inline void BalanceTurn_Clear(BalanceTurn *t) {
    *t = (BalanceTurn){0};
}
static inline bool BalanceMotion8_Maneuver(const BalanceMotion *s, const BalanceTurn *t, uint32_t now) {
    return s->ready && !s->cancel_flags && !s->release_required && !t->release_required && (uint32_t)(now - s->last_ms) < BALANCE_MOTION_STALE_MS && (s->requested != 0 || t->requested != 0 || s->braking || t->braking);
}
float BalanceTurn_Approach(float old, float target, float step);
float BalanceTurn_headroom(float b);
float BalanceTurn_headroom_next(float duty, bool turning);
int BalanceMotion8_Update(BalanceMotion *s, BalanceTurn *t, unsigned permission, uint32_t word, int turn, float position, float pitch, float gyro, float speed, float yaw, float yaw_rate, uint32_t now);
