#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include "tuning.h"
typedef struct {
    float acceleration,duty,speed,equilibrium,rest_sum;
    uint16_t cool,saturated,rest_dwell,rest_samples;
    bool equilibrium_ready;
    bool pressure,limited;
} BalanceGovernor;
void  BalanceGovernor_Reset(BalanceGovernor *g);
void  BalanceGovernor_ResetKeepEquilibrium(BalanceGovernor *g);
void  BalanceGovernor_ObserveRest(BalanceGovernor *g,bool eligible,float pitch,float gyro,
                                  float speed,float yaw_rate);
void  BalanceGovernor_Observe(BalanceGovernor *g,int left,int right,float speed);
void  BalanceGovernor_Anchor(const BalanceGovernor *g,float *reference,float position,int direction);
float BalanceGovernor_Step(BalanceGovernor *g,float old,float target,float rate,int wanted,
                           float pitch,float gyro);
