#ifndef __ESP32_COMM_H__
#define __ESP32_COMM_H__
#ifdef __cplusplus
extern "C" {
#endif
#include "main.h"
#include <stdint.h>
#include <stdbool.h>
#define ESP32_RX_BUF_SIZE   256
#define ESP32_TX_BUF_SIZE   256
    typedef struct {
        uint8_t trigger_calib;
        uint8_t emergency_stop;
        uint8_t arm_request;
        uint8_t arm_profile;
        uint32_t last_cmd_time;
        uint32_t arm_drive_epoch;
        volatile uint32_t drive_epoch;
        volatile uint32_t drive_rx_ms;
        volatile uint32_t drive_word;
        volatile int8_t drive_turn;
        volatile uint8_t drive_speed_preset;
        volatile uint8_t drive_turn_sharp;
    }
    ESP32_Command_t;
    void ESP32_Comm_Init(void);
    void ESP32_Comm_Process(void);
    void ESP32_Comm_FlushRx(void);
    bool ESP32_Comm_SendBytes(const void *data, uint16_t length);
    ESP32_Command_t *ESP32_Comm_GetCommand(void);
    bool ESP32_Comm_SendTelemetry(float pitch, float gyro, float v_act, float v_tgt, int16_t pwm_l, int16_t pwm_r, uint8_t state, float batt_volt, float v_l, float v_r);
#ifdef __cplusplus
}
#endif
#endif
