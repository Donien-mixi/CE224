#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include "tuning.h"
typedef struct {
    float x_ref,v_ref;
    uint32_t last_word,last_ms;
    uint16_t stable,flags;
    bool ready,used,release_required;
    int8_t limit_direction,requested;
    uint16_t blocked_ticks,cancel_flags;
    bool inhibited,recovery_limited,recovery_active;
    uint8_t speed_preset;bool turn_sharp;
    float cancel_origin;
    uint32_t cancel_started_ms;
    bool braking;
    bool hold_anchor;
    uint16_t stop_ticks;
    uint16_t post_rec_ticks;
    uint16_t settle_ticks;
    uint16_t release_ticks;
    int8_t held_dir;
} BalanceMotion;
static inline void BalanceMotion_Clear(BalanceMotion *s) { *s = (BalanceMotion){0}; }
void     BalanceMotion_BeginBrake(BalanceMotion *s, float position, uint32_t now);
void     BalanceMotion_BeginBrakeHold(BalanceMotion *s, uint32_t now);
void     BalanceMotion_Cancel(BalanceMotion *s, float position, float speed,
                              uint16_t reason, uint32_t now);
uint16_t BalanceMotion_Fault(const BalanceMotion *s, float position, uint32_t now);
uint16_t BalanceMotion_Impact(const BalanceMotion *s, bool allow, float gyro, float norm2);
float    BalanceMotion_corner_budget(float b);
float    BalanceMotion_maxhead(float b);
float    BalanceMotion_maxhead_next(float duty, bool active);
int BalanceMotion_Update(BalanceMotion *s, bool allow, uint32_t word, float position,
                         float pitch, float gyro, float speed, uint32_t now);
float BalanceMotion_FilterHook(float old, float target, float rate, int wanted,
                               float pitch, float gyro);
void  BalanceMotion_AnchorHook(float *ref, float position, int wanted);
int   BalanceMotion_GovernorActive(void);
