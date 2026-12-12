#include "balance_motion.h"
#define TWIP_PROBE_LEAD_CUT BALANCE_MOTION_LEAD_CUT
void BalanceMotion_BeginBrake(BalanceMotion *s, float position, uint32_t now) {
    if (!s->braking) {
        s->cancel_origin = position;
        s->cancel_started_ms = now;
    }
    s->braking = true;
    s->stop_ticks = 0;
    s->x_ref = position;
    s->blocked_ticks = 0;
}
void BalanceMotion_BeginBrakeHold(BalanceMotion *s, uint32_t now) {
    BalanceMotion_BeginBrake(s, s->x_ref, now);
    s->hold_anchor = true;
}
void BalanceMotion_Cancel(BalanceMotion *s, float position, float speed, uint16_t reason, uint32_t now) {
    if ((!s->cancel_flags || s->ready) && !s->braking) {
        s->cancel_origin = position;
        s->cancel_started_ms = now;
    }
    s->x_ref = position;
    s->v_ref = fmaxf(-.8f, fminf(.8f, speed));
    s->ready = false;
    s->stable = 0;
    s->release_required = true;
    s->blocked_ticks = 0;
    s->cancel_flags = 64U | reason;
    s->braking = false;
    s->stop_ticks = 0;
}
uint16_t BalanceMotion_Fault(const BalanceMotion *s, float position, uint32_t now) {
    if (!s->braking && (!s->cancel_flags || s->ready))
        return 0;
    if (!isfinite(position) || !isfinite(s->cancel_origin))
        return 512U;
    if (fabsf(position - s->cancel_origin) > (s->braking ? 1.25f : 1.0f))
        return 8U;
    if (s->braking && s->hold_anchor)
        return 0;
    return (uint32_t)
        (now - s->cancel_started_ms) >= 4000U ? 4096U : 0U;
}
uint16_t BalanceMotion_Impact(const BalanceMotion *s, bool allow, float gyro, float norm2) {
    if (!allow || !s->used)
        return 0;
    if (!isfinite(gyro) || !isfinite(norm2))
        return 512U;
    return fabsf(gyro) > 900.0f ? 8192U : 0U;
}
float BalanceMotion_corner_budget(float b) {
    static float budget = 0.0f;
    if (b >= 0.0f)
        budget = b;
    return budget;
}
float BalanceMotion_maxhead(float b) {
    static float scale = 1.0f;
    if (b >= 0.0f)
        scale = b;
    return scale;
}
float BalanceMotion_maxhead_next(float duty, bool active) {
    float sc = BalanceMotion_maxhead(-1.0f);
    if (!active)
        return 1.0f;
    if (duty >= BALANCE_MOTION_MAXHEAD_HI) {
        if (sc > BALANCE_MOTION_MAXHEAD_FLOOR)
            sc -= 0.004f;
    } else  if (duty <= BALANCE_MOTION_MAXHEAD_LO) {
        if (sc < 1.0f)
            sc += 0.002f;
    }
    return sc;
}
__attribute__((weak))float BalanceMotion_FilterHook(float old, float target, float rate, int wanted, float pitch, float gyro) {
    (void)wanted;
    (void)pitch;
    (void)gyro;
    return old + fmaxf(-rate * .005f, fminf(rate * .005f, target - old));
}
__attribute__((weak))void BalanceMotion_AnchorHook(float *ref, float position, int wanted) {
    (void)ref;
    (void)position;
    (void)wanted;
}
__attribute__((weak))int BalanceMotion_GovernorActive(void) {
    return 0;
}
int BalanceMotion_Update(BalanceMotion *s, bool allow, uint32_t word, float position, float pitch, float gyro, float speed, uint32_t now) {
    if (!isfinite(position) || !isfinite(pitch) || !isfinite(gyro) || !isfinite(speed))
        return 0;
    if (word != s->last_word) {
        s->last_word = word;
        s->last_ms = now;
    }
    unsigned code = word & 3U;
    if (code > 2U)
        return 0;
    int dir = code == 1 ? 1 : code == 2 ? -1 : 0;
    bool fresh = (word >> 2) > 0U && (uint32_t)(now - s->last_ms) < BALANCE_MOTION_STALE_MS;
    if (!fresh && dir != 0)
        s->release_required = true;
    s->inhibited = !allow;
    if (allow && fresh && s->ready && !s->release_required && dir != 0 && dir != s->requested) {
        s->x_ref = position;
        s->braking = false;
        s->hold_anchor = false;
        s->stop_ticks = 0;
        s->blocked_ticks = 0;
        if (!BalanceMotion_GovernorActive())
            s->v_ref = fmaxf(s->speed_preset == 2 ? -1.05f : -.8f, fminf(s->speed_preset == 2 ? 1.05f : .8f, speed));
    }
    bool neutral_now = fresh && dir == 0;
    bool stale_now = !fresh && dir != 0;
    if (s->used && !s->cancel_flags && s->held_dir != 0 && (neutral_now || stale_now)) {
        if (stale_now) {
            s->release_ticks = 0;
            s->held_dir = 0;
            BalanceMotion_BeginBrake(s, position, now);
        } else  {
            if (s->release_ticks < 60000U)
                s->release_ticks++;
            if (s->release_ticks >= BALANCE_MOTION_RELEASE_HOLD_TICKS) {
                s->held_dir = 0;
                BalanceMotion_BeginBrake(s, position, now);
            }
        }
    } else  if (fresh && dir != 0)
        s->release_ticks = 0;
    if (dir != 0)
        s->held_dir = (int8_t)dir;
    float error = s->x_ref - position;
    bool lead = dir != 0 && s->used && !s->cancel_flags && !s->braking && dir * error > .30f;
    bool stuck = dir != 0 && s->used && !s->cancel_flags && !s->braking && dir * error > .06f && fabsf(speed) < .05f;
    if (allow && (lead || stuck)) {
        s->blocked_ticks += (uint16_t)(lead ? 3 : 1);
        unsigned evidence = lead || fabsf(s->v_ref) >= .30f ? 60U : dir * s->v_ref >= .15f ? 200U : 300U;
        if (s->blocked_ticks >= evidence)
            BalanceMotion_Cancel(s, position, speed, 128U, now);
    } else
         s->blocked_ticks = 0;
    if (fresh && dir == 0)
        s->release_required = false;
    if (s->cancel_flags && !s->ready && (!allow || fabsf(s->v_ref) > .0001f) && fabsf(speed) < .05f)
        s->x_ref = position;
    if (allow && !s->release_required && !s->cancel_flags) {
        bool anchor_ok = s->used ? fabsf(position - s->x_ref) < .15f : dir == 0;
        bool quiet = fabsf(pitch) <= 6.0f && fabsf(gyro) < 35.0f && fabsf(speed) < (s->cancel_flags ? .15f : .20f) && fabsf(s->v_ref) < .01f && anchor_ok;
        if (quiet) {
            if (s->stable < 60U)
                s->stable++;
        } else  if (fabsf(pitch) > 7.5f || fabsf(gyro) > 45.0f || fabsf(speed) >= .25f)
            s->stable = 0;
        if (s->stable >= 60U)
            s->ready = true;
    }
    int wanted = allow && s->ready && !s->release_required && fresh ? dir : 0;
    if (wanted == 0 && allow && s->ready && !s->release_required && neutral_now && s->release_ticks > 0 && s->release_ticks < BALANCE_MOTION_RELEASE_HOLD_TICKS)
        wanted = s->held_dir;
    if (wanted != 0 && s->braking) {
        s->x_ref = position;
        s->braking = false;
        s->hold_anchor = false;
        s->stop_ticks = 0;
    }
    if (wanted != 0)
        s->cancel_flags = 0;
    bool limited = wanted * (s->x_ref - position) > .20f;
    float speed_limit = s->recovery_limited ? fminf(BALANCE_MOTION_SPEED, s->recovery_active ? .25f : .50f) : BALANCE_MOTION_SPEED;
    if (s->speed_preset == 2)
        speed_limit *= BalanceMotion_maxhead(-1.0f);
#if TWIP_PROBE_LEAD_CUT
    float target = limited ? 0 : speed_limit * wanted;
#else
    float target = speed_limit * wanted;
    if (limited) {
        if (fabsf(speed) >= .30f)
            s->x_ref = position + wanted * .20f;
        else
             target = 0;
    }
#endif
    float cb = BalanceMotion_corner_budget(-1.0f);
    if (cb > 0.0f) {
        if (target > cb)
            target = cb;
        else  if (target < -cb)
            target = -cb;
    }
    if (wanted != 0)
        s->used = true;
    float old = s->v_ref;
    float rate = old * target < 0 ? BALANCE_MOTION_REVERSE_DECEL : fabsf(target) < fabsf(old) ? BALANCE_MOTION_DECEL : BALANCE_MOTION_ACCEL;
    if (s->recovery_limited && old * target >= 0 && fabsf(target) > fabsf(old))
        rate = fminf(rate, .30f);
    s->v_ref = BalanceMotion_FilterHook(old, target, rate, wanted, pitch, gyro);
    if (s->used && !s->cancel_flags) {
        if (s->braking) {
            if (fabsf(old) > .0001f && !s->hold_anchor)
                s->x_ref = position;
            bool stopped = fabsf(speed) < .06f && fabsf(s->v_ref) < .01f && fabsf(pitch) <= 6 && fabsf(gyro) < 25;
            if (stopped) {
                if (s->stop_ticks < 20U)
                    s->stop_ticks++;
            } else
                 s->stop_ticks = 0;
            if (s->stop_ticks >= 20U) {
                s->braking = false;
                s->v_ref = 0;
                if (!s->hold_anchor)
                    s->x_ref = position;
                s->hold_anchor = false;
            }
        } else  if (allow) {
            if (!s->hold_anchor && s->stop_ticks >= 20U && s->stop_ticks < 40U && fabsf(s->v_ref) < .0001f && fabsf(speed) < .02f && fabsf(pitch) <= 6 && fabsf(gyro) < 20) {
                s->stop_ticks++;
                if (s->stop_ticks >= 40U)
                    s->x_ref = position;
            }
            if (!s->braking && !s->cancel_flags && !s->recovery_active && !s->recovery_limited && fabsf(s->v_ref) < .005f && fabsf(speed) < .02f) {
                if (s->settle_ticks < 60000U)
                    s->settle_ticks++;
            } else
                 s->settle_ticks = 0;
            if (s->settle_ticks >= 600U) {
                float err = s->x_ref - position;
                if (fabsf(err) <= BALANCE_MOTION_HOLD_SPAN) {
                    float step = BALANCE_MOTION_HOLD_RELAX * .005f;
                    s->x_ref = fabsf(err) <= step ? position : s->x_ref - copysignf(step, err);
                }
            }
            s->x_ref += .5f * (old + s->v_ref) * .005f;
        } else  if (!s->recovery_active)
            s->x_ref = position;
    }
    if (allow && wanted && !s->braking && !s->cancel_flags)
        BalanceMotion_AnchorHook(&s->x_ref, position, wanted);
    s->requested = (int8_t)(fresh ? dir : 0);
    s->flags = (s->ready && !s->release_required ? 1U : 0U) | (fabsf(s->v_ref) > .0001f ? 2U : 0U) | (target == 0 && fabsf(s->v_ref) > .0001f ? 4U : 0U) | (limited ? 8U : 0U) | (s->release_required ? 16U : 0U) | (s->used ? 32U : 0U) | s->cancel_flags | (s->speed_preset ? 256U : 0U) | (s->braking ? 1028U : 0U) | (s->recovery_limited ? 32768U : 0U);
    return isfinite(s->x_ref) && isfinite(s->v_ref);
}
