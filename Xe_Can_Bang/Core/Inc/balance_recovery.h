#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include "balance_interlock.h"
#include "tuning.h"
typedef struct {
    uint32_t started_ms;
    uint16_t stable;
    uint16_t quiet;
    uint16_t episodes;
    uint16_t overspeed;
    bool primed;
    bool active;
    float distance_limit;
} BalanceRecovery;
static inline void BalanceRecovery_Clear(BalanceRecovery *s) { *s = (BalanceRecovery){0}; }
void     BalanceRecovery_Impact(BalanceRecovery *s, bool allow, bool moved,
                                float gyro, float norm2, float position, float budget, uint32_t now);
bool     BalanceRecovery_OverSpeed(BalanceRecovery *s, bool allow, float speed,
                                   float reference, float position, float budget,
                                   float envelope, uint32_t now);
uint16_t BalanceRecovery_UpdateMode(BalanceRecovery *s, bool allow, float pitch, float gyro,
                                    float speed, float position, float base_budget,
                                    uint32_t now, bool maneuver);
uint16_t BalanceRecovery_Update(BalanceRecovery *s, bool allow, float pitch, float gyro,
                                float speed, float position, float base_budget, uint32_t now);
unsigned BalanceRecovery_DriveMode(const BalanceRecovery *s, bool eligible,
                                   float pitch, float gyro, float speed, float reference);
float    BalanceRecovery_Angle(const BalanceRecovery *s, float ordinary);
float    BalanceRecovery_Speed(const BalanceRecovery *s, float ordinary);
float    BalanceRecovery_Distance(const BalanceRecovery *s, float ordinary);
