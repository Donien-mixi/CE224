#include "balance_governor.h"
void BalanceGovernor_Reset(BalanceGovernor *g) {
    *g = (BalanceGovernor){0};
}
void BalanceGovernor_ResetKeepEquilibrium(BalanceGovernor *g) {
    float e = g->equilibrium;
    bool r = g->equilibrium_ready;
    *g = (BalanceGovernor){0};
    g->equilibrium = e;
    g->equilibrium_ready = r;
}
void BalanceGovernor_ObserveRest(BalanceGovernor *g, bool eligible, float pitch, float gyro, float speed, float yaw_rate) {
    if (!eligible || !isfinite(pitch) || !isfinite(gyro) || !isfinite(speed) || !isfinite(yaw_rate) || fabsf(pitch) > 8 || fabsf(gyro) > 60 || fabsf(speed) > .10f || fabsf(yaw_rate) > .4f) {
        g->rest_dwell = g->rest_samples = 0;
        g->rest_sum = 0;
        return;
    }
    if (g->rest_dwell < BALANCE_GOV_REST_DWELL) {
        g->rest_dwell++;
        return;
    }
    if (fabsf(pitch) > 6 || fabsf(gyro) > 25 || fabsf(speed) > .04f || fabsf(yaw_rate) > .15f)
        return;
    g->rest_sum += pitch;
    g->rest_samples++;
    if (g->rest_samples >= BALANCE_GOV_REST_SAMPLES) {
        float mean = g->rest_sum / g->rest_samples;
        g->equilibrium = fabsf(mean) < .50f ? 0 : fmaxf(-2.0f, fminf(2.0f, mean));
        g->equilibrium_ready = true;
        g->rest_samples = 0;
        g->rest_sum = 0;
    }
}
void BalanceGovernor_Observe(BalanceGovernor *g, int left, int right, float speed) {
    g->speed = speed;
    float duty = fmaxf(fabsf((float)left), fabsf((float)right)) / 2499.0f;
    g->duty += .125f * (fminf(1.0f, duty) - g->duty);
    if (duty >= .985f) {
        if (g->saturated < 1000)
            g->saturated++;
    } else
         g->saturated = 0;
}
void BalanceGovernor_Anchor(const BalanceGovernor *g, float *reference, float position, int direction) {
    if (g->pressure && g->duty > BALANCE_GOV_ANCHOR_DUTY && direction * (*reference - position) > .10f)
         * reference = position + direction * .10f;
}
float BalanceGovernor_Step(BalanceGovernor *g, float old, float target, float rate, int wanted, float pitch, float gyro) {
    if (!isfinite(old) || !isfinite(target) || !isfinite(pitch) || !isfinite(gyro) || !isfinite(rate) || !isfinite(g->acceleration) || !isfinite(g->duty) || !isfinite(g->speed) || !isfinite(g->equilibrium))
        return NAN;
    float requested = fabsf(target);
    pitch -= g->equilibrium;
    bool quick_launch = wanted != 0 && fabsf(old) < .50f && old * target >= 0;
    int direction = old > .02f ? 1 : old < -.02f ? -1 : wanted;
    float predicted = direction * (pitch + .10f * gyro);
    bool accelerating = wanted != 0 && old * target >= 0 && fabsf(target) > fabsf(old) + .00001f;
    if (g->duty > .90f || predicted > (quick_launch ? BALANCE_GOV_LEAN_LAUNCH_DEG : BALANCE_GOV_LEAN_DEG) || direction * (old - g->speed) > (accelerating ? .30f : .12f)) {
        g->pressure = true;
        g->cool = 0;
    } else  if (g->duty < .85f && (quick_launch ? (predicted < BALANCE_GOV_LEAN_LAUNCH_DEG - 2.0f && fabsf(pitch) < BALANCE_GOV_LEAN_LAUNCH_DEG && fabsf(gyro) < BALANCE_GOV_LAUNCH_GYRO) : (fabsf(pitch) < BALANCE_GOV_CLEAR_DEG && fabsf(gyro) < BALANCE_GOV_CLEAR_GYRO)) && fabsf(old - g->speed) < .08f) {
        if (g->cool < 60)
            g->cool++;
        if (g->cool >= (quick_launch ? 20 : 60))
            g->pressure = false;
    } else
         g->cool = 0;
    g->limited = accelerating && g->pressure;
    bool deadlock = false;
    bool retreat = wanted != 0 && old * target > 0 && fabsf(old) > .15f && (g->saturated >= 8 || predicted > BALANCE_GOV_LEAN_DEG + 2.5f);
    if (g->limited && wanted != 0 && fabsf(g->speed) < .05f && fabsf(old) < .15f) {
        target = direction * .15f;
        deadlock = true;
    }
    if (retreat) {
        target = old - direction * .01f;
        g->limited = true;
    }
    bool braking = old * target < 0 || fabsf(target) < fabsf(old) - .00001f;
    float cap = braking ? fminf(rate, BALANCE_GOV_BRAKE_CAP) : fminf(rate, requested <= .50001f ? .60f : fabsf(old) > .50f ? .22f : .50f);
    if (g->limited && !deadlock)
        cap = fminf(cap, BALANCE_GOV_CRAWL);
    if (retreat)
        cap = .10f;
    float jerk = (braking || g->limited) ? 2.5f : 2.0f;
    if (wanted == 0 && old * g->acceleration > 0)
        g->acceleration = 0;
    if (old * target < 0 && g->acceleration * (target - old) < 0)
        g->acceleration = 0;
    float attainable = fminf(cap, sqrtf(2.0f * jerk * fabsf(target - old)));
    float desired = fmaxf(-attainable, fminf(attainable, (target - old) / .005f));
    g->acceleration += fmaxf(-jerk * .005f, fminf(jerk * .005f, desired - g->acceleration));
    float next = old + g->acceleration * .005f;
    if (wanted == 0 && fabsf(next) > fabsf(old)) {
        next = old;
        g->acceleration = 0;
    }
    if (target != old && (target - old) * (target - next) <= 0) {
        next = target;
        g->acceleration = 0;
    }
    return next;
}
