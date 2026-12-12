#ifndef __BMI160_H__
#define __BMI160_H__
#ifdef __cplusplus
extern "C" {
#endif
#include "main.h"
#include "i2c.h"
#include <stdint.h>
#include <stdbool.h>
#define BMI160_I2C_ADDR             (0x68 << 1)
#define BMI160_REG_CHIP_ID          0x00
#define BMI160_REG_DATA_0           0x0C
#define BMI160_REG_ACC_CONF         0x40
#define BMI160_REG_ACC_RANGE        0x41
#define BMI160_REG_GYR_CONF         0x42
#define BMI160_REG_GYR_RANGE        0x43
#define BMI160_REG_CMD              0x7E
#define BMI160_CMD_ACC_MODE_NORMAL  0x11
#define BMI160_CMD_GYR_MODE_NORMAL  0x15
#define BMI160_CMD_SOFT_RESET       0xB6
#define BMI160_GYRO_SCALE_2000DPS   (1.0f / 16.4f)
#define BMI160_ACCEL_SCALE_8G       (1.0f / 4096.0f)
    typedef struct {
        int16_t gx_raw;
        int16_t gy_raw;
        int16_t gz_raw;
        int16_t ax_raw;
        int16_t ay_raw;
        int16_t az_raw;
    }
    BMI160_RawData_t;
    typedef struct {
        float gx;
        float gy;
        float gz;
        float ax;
        float ay;
        float az;
    }
    BMI160_Data_t;
    bool BMI160_Init(void);
    void BMI160_GetHealth(uint32_t health[4]);
    bool BMI160_Read_All(BMI160_Data_t *data);
    void BMI160_GetLastRaw(BMI160_RawData_t *raw);
    bool BMI160_GetConfig(uint8_t config[6]);
    void BMI160_GetBias(float bias[3]);
    void BMI160_Calibrate_Gyro(uint16_t samples);
    bool BMI160_CalibrationOK(void);
#ifdef __cplusplus
}
#endif
#endif
