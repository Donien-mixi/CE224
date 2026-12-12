#include "balance_recovery.h"
#define TWIP_PROBE_IMMEDIATE_MANEUVER BALANCE_RECOVERY_IMMEDIATE_MANEUVER
uint16_t BalanceRecovery_UpdateMode(BalanceRecovery *s, bool allow, float pitch, float gyro, float speed, float position, float base_budget, uint32_t now, bool maneuver) {
    if (!allow) {
        BalanceRecovery_Clear(s);
        return 0;
    }
    if (!isfinite(pitch) || !isfinite(gyro) || !isfinite(speed) || !isfinite(position) || !isfinite(base_budget))
        return 512U;
    if (!s->active) {
        bool stable = fabsf(pitch) <= 8.0f && fabsf(gyro) < 25.0f && fabsf(speed) < .15f;
        if (stable) {
            if (s->stable < 100)
                s->stable++;
        } else
             s->stable = 0;
        if (s->stable >= 100)
            s->primed = true;
        float tilt_trigger = maneuver ? BALANCE_RECOVERY_TILT_MANEUVER : BALANCE_RECOVERY_TILT_IDLE;
        bool suspect = fabsf(pitch) >= tilt_trigger || fabsf(speed) >= .35f;
        bool gyro_spike = fabsf(gyro) >= BALANCE_RECOVERY_GYRO_DPS;
        if (s->primed && maneuver && (suspect || gyro_spike)) {
            if (s->quiet < 12U)
                s->quiet++;
        } else
             s->quiet = 0;
#if TWIP_PROBE_IMMEDIATE_MANEUVER
        bool trigger = s->primed && (gyro_spike || suspect);
#else
        bool trigger = s->primed && (!maneuver ? (gyro_spike || suspect) : ((suspect || gyro_spike) && s->quiet >= 12U));
#endif
        if (trigger) {
            s->active = true;
            s->primed = false;
            s->quiet = 0;
            s->started_ms = now;
            if (s->episodes < 65535)
                s->episodes++;
            s->distance_limit = fminf(1.0f, fmaxf(base_budget, fabsf(position) + .80f));
        }
    }
    if (!s->active)
        return 0;
    bool quiet = fabsf(pitch) <= 6.0f && fabsf(gyro) < 25.0f && fabsf(speed) < .15f && fabsf(position) <= base_budget;
    if (quiet)
        s->quiet++;
    else
         s->quiet = 0;
    if (s->quiet >= 60) {
        s->active = false;
        s->stable = 0;
        s->quiet = 0;
        s->primed = true;
        return 0;
    }
    return (uint32_t)
        (now - s->started_ms) >= BALANCE_RECOVERY_TIMEOUT_MS ? 4096U : 0;
}
uint16_t BalanceRecovery_Update(BalanceRecovery *s, bool allow, float pitch, float gyro, float speed, float position, float base_budget, uint32_t now) {
    return BalanceRecovery_UpdateMode(s, allow, pitch, gyro, speed, position, base_budget, now, false);
}
void BalanceRecovery_Impact(BalanceRecovery *s, bool allow, bool moved, float gyro, float norm2, float position, float budget, uint32_t now) {
    if (!allow || !moved || s->active || !isfinite(gyro) || !isfinite(norm2) || !isfinite(position) || !isfinite(budget))
        return;
    if (fabsf(gyro) > 250.0f && (norm2 > 4.0f || norm2 < .16f)) {
        s->active = true;
        s->primed = false;
        s->quiet = 0;
        s->started_ms = now;
        if (s->episodes < 65535U)
            s->episodes++;
        s->distance_limit = fminf(1.0f, fmaxf(budget, fabsf(position) + .80f));
    }
}
bool BalanceRecovery_OverSpeed(BalanceRecovery *s, bool allow, float speed, float reference, float position, float budget, float envelope, uint32_t now) {
    if (!isfinite(speed) || !isfinite(reference) || !isfinite(position) || !isfinite(budget) || !isfinite(envelope)) {
        s->overspeed = 0U;
        return false;
    }
    if (!allow || s->active) {
        s->overspeed = 0U;
        return false;
    }
    float ceiling = BalanceInterlock_Ceiling(envelope, reference) - BALANCE_RECOVERY_OVERSPEED_SLACK;
    float error = speed - reference;
    if (fabsf(speed) > ceiling && speed * error > 0.0f) {
        if (s->overspeed < 60000U)
            s->overspeed++;
    } else
         s->overspeed = 0U;
    if (s->overspeed < BALANCE_RECOVERY_OVERSPEED_TICKS)
        return false;
    s->overspeed = 0U;
    s->active = true;
    s->primed = false;
    s->quiet = 0;
    s->started_ms = now;
    if (s->episodes < 65535U)
        s->episodes++;
    s->distance_limit = fminf(1.0f, fmaxf(budget, fabsf(position) + .80f));
    return true;
}
unsigned BalanceRecovery_DriveMode(const BalanceRecovery *s, bool eligible, float pitch, float gyro, float speed, float reference) {
    if (!eligible || !isfinite(pitch) || !isfinite(gyro) || !isfinite(speed) || !isfinite(reference))
        return 0;
    if (!s->active)
        return 1;
    return fabsf(pitch) <= 6.0f && fabsf(gyro) <= 25.0f && fabsf(speed) <= .35f && fabsf(reference) <= .35f ? 2U : 3U;
}
float BalanceRecovery_Angle(const BalanceRecovery *s, float ordinary) {
    return s->active ? fmaxf(ordinary, 50.0f) : ordinary;
}
float BalanceRecovery_Speed(const BalanceRecovery *s, float ordinary) {
    return s->active ? fmaxf(ordinary, 1.20f) : ordinary;
}
float BalanceRecovery_Distance(const BalanceRecovery *s, float ordinary) {
    return s->active ? fmaxf(ordinary, s->distance_limit) : ordinary;
}
