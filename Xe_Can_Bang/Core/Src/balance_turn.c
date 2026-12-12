#include "balance_turn.h"
#define TWIP_PROBE_LATERAL_MEASURED BALANCE_TURN_LATERAL_FROM_MEASURED
float BalanceTurn_Approach(float old, float target, float step) {
    return old + fmaxf(-step, fminf(step, target - old));
}
float BalanceTurn_headroom(float b) {
    static float scale = 1.0f;
    if (b >= 0.0f)
        scale = b;
    return scale;
}
float BalanceTurn_headroom_next(float duty, bool turning) {
    float sc = BalanceTurn_headroom(-1.0f);
    if (!turning)
        return 1.0f;
    if (duty >= BALANCE_TURN_HEADROOM_HI) {
        if (sc > BALANCE_TURN_HEADROOM_FLOOR)
            sc -= 0.004f;
    } else  if (duty <= BALANCE_TURN_HEADROOM_LO) {
        if (sc < 1.0f)
            sc += 0.002f;
    }
    return sc;
}
int BalanceMotion8_Update(BalanceMotion *s, BalanceTurn *t, unsigned permission, uint32_t word, int turn, float position, float pitch, float gyro, float speed, float yaw, float yaw_rate, uint32_t now) {
    if (permission > 3U)
        return 0;
    bool allow = permission == 1U || permission == 2U;
    bool recovering = permission == 2U || permission == 3U;
    if (recovering && !s->recovery_active && s->used && !s->cancel_flags) {
        BalanceMotion_BeginBrakeHold(s, now);
    }
    if (recovering)
        s->recovery_limited = true;
    s->recovery_active = recovering;
    if (recovering)
        s->post_rec_ticks = 0U;
    else  if (s->recovery_limited) {
        if (s->post_rec_ticks < 60000U)
            s->post_rec_ticks++;
        if (s->post_rec_ticks >= 300U) {
            s->recovery_limited = false;
            s->post_rec_ticks = 0U;
        }
    } else
         s->post_rec_ticks = 0U;
    if (turn < -1 || turn > 1 || !isfinite(yaw_rate) || !isfinite(yaw) || !isfinite(t->psi_ref) || !isfinite(t->w_ref))
        return 0;
    uint32_t last = word != s->last_word ? now : s->last_ms;
    bool fresh = (word >> 2) > 0U && (uint32_t)(now - last) < BALANCE_MOTION_STALE_MS;
    bool neutral = (word & 3U) == 0U && turn == 0;
    bool linear_neutral = (word & 3U) == 0U;
    if (permission == 1U && fresh && s->ready && !s->release_required && !t->release_required && !s->cancel_flags && ((!linear_neutral && (int)(word & 3U) != (s->requested > 0 ? 1 : s->requested < 0 ? 2 : 0)) || (turn != 0 && turn != t->requested)))
        s->recovery_limited = false;
    if (allow && fresh && turn && linear_neutral && s->ready && !s->release_required && !t->release_required && (t->requested == 0 || s->requested != 0)) {
        s->x_ref = position;
        s->blocked_ticks = 0;
        if (fabsf(s->v_ref) < .01f && fabsf(speed) < .06f) {
            s->braking = false;
            s->stop_ticks = 0;
        }
    }
    if (allow && fresh && neutral && t->requested != 0 && !s->cancel_flags) {
        BalanceMotion_BeginBrake(s, position, now);
    }
    if (t->used && (!fresh || (s->cancel_flags && !s->ready)))
        t->release_required = true;
    if (fresh && neutral)
        t->release_required = false;
    if (!BalanceMotion_Update(s, allow && !t->release_required, word, position, pitch, gyro, speed, now))
        return 0;
    bool enabled = allow && s->ready && !s->release_required && !t->release_required && fresh;
    int wanted = enabled ? turn : 0;
    if (wanted) {
        t->braking = false;
        t->stop_ticks = 0;
        t->psi_ref = yaw;
    } else  if (t->used && t->requested != 0) {
        t->braking = true;
        t->stop_ticks = 0;
        t->psi_ref = yaw;
    }
    if (wanted && fabsf(t->w_ref) > .35f && fabsf(yaw_rate) < .08f) {
        if (t->blocked_ticks < 200U)
            t->blocked_ticks++;
    } else
         t->blocked_ticks = 0;
    if (t->blocked_ticks >= 200U) {
        BalanceMotion_Cancel(s, position, speed, 128U, now);
        s->flags = (s->flags & ~1U) | s->cancel_flags | 16U;
        t->release_required = true;
        t->blocked_ticks = 0;
        wanted = 0;
    }
    if (wanted) {
        t->used = true;
        s->used = true;
        s->cancel_flags = 0;
        s->flags &= (uint16_t)~(64U | 128U);
        s->flags |= 32U;
    }
    if (t->used && s->cancel_flags) {
        t->psi_ref = yaw;
        t->braking = true;
    }
    bool pivoting = (word & 3U) == 0;
    if (wanted == 0) {
        t->hold_sign = 0;
        t->hold_ticks = 0;
    } else  if (t->hold_sign != (int8_t)wanted) {
        t->hold_sign = (int8_t)wanted;
        t->hold_ticks = 0;
    } else  if (t->hold_ticks < 60000U)
        t->hold_ticks++;
    float base_rate, max_diag;
    if (pivoting) {
        if (s->turn_sharp) {
            base_rate = BALANCE_TURN_PURE_MAX;
            max_diag = BALANCE_TURN_PURE_MAX;
        } else  {
            base_rate = BALANCE_TURN_PURE_RATE;
            max_diag = base_rate;
        }
    } else  {
        base_rate = BALANCE_TURN_DIAGONAL_RATE;
        max_diag = s->turn_sharp ? (s->speed_preset == 2 ? BALANCE_TURN_MAX_DIAG_90 : s->speed_preset == 3 ? BALANCE_TURN_MAX_DIAG_50 : s->speed_preset ? BALANCE_TURN_MAX_DIAG_80 : BALANCE_TURN_MAX_DIAG_50) : base_rate;
    }
    float requested_rate = base_rate;
    if (s->turn_sharp && !pivoting && t->hold_ticks >= (BALANCE_TURN_RAMP_DELAY_MS / 5U)) {
        float extra = (float)(t->hold_ticks - BALANCE_TURN_RAMP_DELAY_MS / 5U) * 0.005f * BALANCE_TURN_RAMP_ACCEL;
        requested_rate = fminf(max_diag, base_rate + extra);
    }
    float max_rate = requested_rate;
    if (s->recovery_limited)
        max_rate = fminf(max_rate, s->recovery_active ? .40f : .80f);
    float envelope = s->speed_preset == 2 ? BALANCE_TURN_WHEEL_ENV_80 : (s->speed_preset == 1) ? BALANCE_TURN_WHEEL_ENV_72 : BALANCE_TURN_WHEEL_ENV_50;
    float guard = fmaxf(fabsf(s->v_ref), fabsf(speed) - .10f);
    float wheel_cap = fmaxf(.10f, 2.0f * (envelope - guard) / .262f);
#if TWIP_PROBE_LATERAL_MEASURED
    float lateral_cap = fabsf(speed) > .1f ? BALANCE_TURN_LATERAL_ACCEL / fabsf(speed) : max_rate;
#else
    float lateral_cap = guard > .1f ? BALANCE_TURN_LATERAL_ACCEL / guard : max_rate;
#endif
    max_rate = fminf(max_rate, fminf(wheel_cap, lateral_cap));
    float target = max_rate * BalanceTurn_headroom(-1.0f) * wanted;
    float lead = wanted * (t->psi_ref - yaw);
    float tracking = fmaxf(0, fminf(1, (.50f - lead) / .25f));
    float balance = fmaxf(0, fminf(1, (BALANCE_TURN_LEAN_FULL - fabsf(pitch - t->lean_ref)) / BALANCE_TURN_LEAN_SPAN));
    float center = linear_neutral ? fmaxf(BALANCE_TURN_CENTER_FLOOR, fminf(1, (BALANCE_TURN_CENTER_KNEE - fabsf(s->x_ref - position)) / BALANCE_TURN_CENTER_SPAN)) : 1.0f;
    target *= tracking * balance * center;
    if (wanted && (max_rate < requested_rate - .001f || tracking < .999f || balance < .999f || center < .999f))
        s->flags |= 512U;
    float old = t->w_ref;
    float acceleration = (old * target < 0 || fabsf(target) < fabsf(old)) ? BALANCE_TURN_DECEL : BALANCE_TURN_ACCEL;
    t->w_ref = wanted ? BalanceTurn_Approach(old, target, acceleration * .005f) : 0;
    if (fabsf(t->w_ref) > .0001f) {
        s->flags |= 2U;
        if (target == 0)
            s->flags |= 4U;
    }
    if (t->used && (wanted || t->braking))
        t->psi_ref = yaw;
    if (t->braking) {
        if (t->stop_ticks < 60000U)
            t->stop_ticks++;
        bool stopped = fabsf(yaw_rate) < .08f && fabsf(t->w_ref) < .01f;
        if (stopped || t->stop_ticks >= 120U) {
            t->braking = false;
            t->w_ref = 0;
            t->psi_ref = yaw;
            t->stop_ticks = 0;
        }
    }
    t->rate_mode = wanted ? 1U : t->braking ? 2U : 0U;
    if (t->rate_mode)
        s->flags |= 2048U;
    if (t->braking)
        s->flags |= 4U;
    if (t->used)
        t->psi_ref = yaw + fmaxf(-.60f, fminf(.60f, t->psi_ref - yaw));
    if (t->release_required)
        s->flags |= 16U;
    if (allow && s->cancel_flags && !s->ready && fabsf(pitch) <= 6 && fabsf(gyro) < 25 && fabsf(speed) < .10f && fabsf(yaw_rate) < .30f && fabsf(s->v_ref) < .01f && fabsf(t->w_ref) < .01f) {
        if (t->quiet < 40U)
            t->quiet++;
    } else
         t->quiet = 0;
    if (t->quiet >= 40U) {
        s->cancel_flags = 0;
        s->cancel_started_ms = 0;
        s->ready = true;
        s->stable = 100;
        s->x_ref = position;
        s->v_ref = 0;
        s->braking = false;
        s->stop_ticks = 0;
        s->release_required = true;
        t->release_required = true;
        t->psi_ref = yaw;
        t->w_ref = 0;
        t->braking = false;
        t->stop_ticks = 0;
        t->quiet = 0;
        t->rate_mode = 0;
        s->flags = (s->flags & ~(1U | 2U | 4U | 64U | 128U | 1024U | 2048U)) | 16U;
    }
    t->requested = (int8_t)(fresh ? turn : 0);
    BalanceMotion_corner_budget(fabsf(t->w_ref) > 0.30f ? BalanceTurn_headroom(-1.0f) * fmaxf(0.35f, BALANCE_TURN_VNL_BUDGET - fabsf(t->w_ref) * BALANCE_TURN_HALF_TRACK) : 0.0f);
    return isfinite(t->psi_ref) && isfinite(t->w_ref);
}
