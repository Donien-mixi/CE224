#pragma once
#include <math.h>
#include "balance_profile.h"
static inline float BalanceTrim_Left(float pwm, float amount, float max_pwm) {
    if (!isfinite(pwm))
        return pwm;
    if (!isfinite(amount) || amount <= 0.0f)
        return pwm;
    if (max_pwm <= 0.0f)
        return pwm;
    if (pwm > 0.5f)
        return fminf(pwm + amount, max_pwm);
    if (pwm < -0.5f)
        return fmaxf(pwm - amount, -max_pwm);
    return pwm;
}
