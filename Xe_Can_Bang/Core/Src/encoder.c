#include "encoder.h"
static Encoder_Data_t enc_left  = {0};
static Encoder_Data_t enc_right = {0};
static uint16_t prev_cnt_left  = 0;
static uint16_t prev_cnt_right = 0;
void Encoder_Init(void)
{
    HAL_TIM_Encoder_Start(&htim2, TIM_CHANNEL_ALL);
    HAL_TIM_Encoder_Start(&htim3, TIM_CHANNEL_ALL);
    Encoder_Reset();
}
void Encoder_Reset(void)
{
    __HAL_TIM_SET_COUNTER(&htim2, 0);
    __HAL_TIM_SET_COUNTER(&htim3, 0);
    prev_cnt_left  = 0;
    prev_cnt_right = 0;
    enc_left.total_ticks        = 0;
    enc_left.delta_ticks        = 0;
    enc_left.velocity_raw       = 0.0f;
    enc_left.velocity_filtered  = 0.0f;
    enc_right.total_ticks       = 0;
    enc_right.delta_ticks       = 0;
    enc_right.velocity_raw      = 0.0f;
    enc_right.velocity_filtered = 0.0f;
}
void Encoder_Update(float dt)
{
    if (dt <= 0.0001f) return;
    uint16_t curr_cnt_left  = (uint16_t)__HAL_TIM_GET_COUNTER(&htim2);
    uint16_t curr_cnt_right = (uint16_t)__HAL_TIM_GET_COUNTER(&htim3);
    int16_t delta_l = (int16_t)(curr_cnt_left - prev_cnt_left);
    int16_t delta_r = -(int16_t)(curr_cnt_right - prev_cnt_right);
    prev_cnt_left  = curr_cnt_left;
    prev_cnt_right = curr_cnt_right;
    enc_left.delta_ticks  = delta_l;
    enc_right.delta_ticks = delta_r;
    enc_left.total_ticks  += delta_l;
    enc_right.total_ticks += delta_r;
    enc_left.velocity_raw  = ((float)delta_l * METERS_PER_TICK) / dt;
    enc_right.velocity_raw = ((float)delta_r * METERS_PER_TICK) / dt;
    enc_left.velocity_filtered = (1.0f - ENCODER_LPF_BETA) * enc_left.velocity_raw
                               + ENCODER_LPF_BETA * enc_left.velocity_filtered;
    enc_right.velocity_filtered = (1.0f - ENCODER_LPF_BETA) * enc_right.velocity_raw
                                + ENCODER_LPF_BETA * enc_right.velocity_filtered;
}
float Encoder_GetLeftVelocity(void)
{
    return enc_left.velocity_filtered;
}
float Encoder_GetRightVelocity(void)
{
    return enc_right.velocity_filtered;
}
float Encoder_GetAverageVelocity(void)
{
    return (enc_left.velocity_filtered + enc_right.velocity_filtered) * 0.5f;
}
void Encoder_GetHardwareTicks(int32_t *left, int32_t *right)
{
    *left = enc_left.total_ticks;
    *right = -enc_right.total_ticks;
}
