#ifndef __BUZZER_LED_H__
#define __BUZZER_LED_H__
#ifdef __cplusplus
extern "C" {
#endif
#include "main.h"
#include <stdint.h>
    typedef enum {
        LED_PATTERN_OFF = 0,
        LED_PATTERN_ON,
        LED_PATTERN_SLOW_BLINK,
        LED_PATTERN_FAST_BLINK,
        LED_PATTERN_HEARTBEAT,
        LED_PATTERN_ALARM
    }
    LED_Pattern_t;
    void BuzzerLED_Init(void);
    void Buzzer_On(void);
    void Buzzer_Off(void);
    void Buzzer_Toggle(void);
    void Buzzer_BeepAsync(uint16_t duration_ms);
    void LED_On(void);
    void LED_Off(void);
    void LED_Toggle(void);
    void LED_SetPattern(LED_Pattern_t pattern);
    void BuzzerLED_Update(uint32_t current_tick_ms);
#ifdef __cplusplus
}
#endif
#endif
