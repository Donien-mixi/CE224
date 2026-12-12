#include "bmi160.h"
#include "filter.h"
#include <stdio.h>
#include <math.h>
static float gyro_bias_x = 0.0f;
static float gyro_bias_y = 0.0f;
static float gyro_bias_z = 0.0f;
static uint8_t s_bmi160_i2c_addr = (0x68 << 1);
static BMI160_RawData_t s_last_raw;
static bool calibration_ok;
static uint16_t read_errors, retry_ok;
static uint32_t last_error, last_error_ms;
bool BMI160_CalibrationOK(void) {
    return calibration_ok;
}
void BMI160_GetHealth(uint32_t health[4]) {
    health[0] = read_errors;
    health[1] = retry_ok;
    health[2] = last_error;
    health[3] = last_error_ms;
}
static bool BMI160_WriteReg(uint8_t reg, uint8_t value) {
    if (HAL_I2C_Mem_Write(&hi2c1, s_bmi160_i2c_addr, reg, I2C_MEMADD_SIZE_8BIT, &value, 1, 2) == HAL_OK) {
        return true;
    }
    return false;
}
static bool BMI160_ReadTimed(uint8_t reg, uint8_t *buffer, uint16_t len, uint32_t timeout) {
    HAL_StatusTypeDef result;
    uint32_t stop_wait = DWT->CYCCNT;
    for (unsigned i = 0; HAL_I2C_GetState(&hi2c1) == HAL_I2C_STATE_READY && __HAL_I2C_GET_FLAG(&hi2c1, I2C_FLAG_BUSY) && i < 2048U; i++) {
        if ((uint32_t)(DWT->CYCCNT - stop_wait) >= SystemCoreClock / 1000000U * 20U)
            break;
    }
    if (HAL_I2C_GetState(&hi2c1) != HAL_I2C_STATE_READY || __HAL_I2C_GET_FLAG(&hi2c1, I2C_FLAG_BUSY)) {
        last_error = 0x80000000U;
        result = HAL_BUSY;
    } else {
        result = HAL_I2C_Mem_Read(&hi2c1, s_bmi160_i2c_addr, reg, I2C_MEMADD_SIZE_8BIT, buffer, len, timeout);
        if (result == HAL_OK)
            return true;
        last_error = HAL_I2C_GetError(&hi2c1);
        if (!last_error)
            last_error = result == HAL_TIMEOUT ? HAL_I2C_ERROR_TIMEOUT : 0x80000000U;
    }
    if (read_errors < UINT16_MAX)
        read_errors++;
    last_error_ms = HAL_GetTick();
    return false;
}
static bool BMI160_ReadReg(uint8_t reg, uint8_t *buffer, uint16_t len) {
    return BMI160_ReadTimed(reg, buffer, len, 2);
}
static bool BMI160_ResetBus(void) {
    HAL_I2C_DeInit(&hi2c1);
    GPIO_InitTypeDef pins = {0};
    pins.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    pins.Mode = GPIO_MODE_OUTPUT_OD;
    pins.Pull = GPIO_PULLUP;
    pins.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8 | GPIO_PIN_9, GPIO_PIN_SET);
    HAL_GPIO_Init(GPIOB, &pins);
    HAL_Delay(1);
    bool free = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_8) == GPIO_PIN_SET;
    for (unsigned i = 0; free && i < 9 && HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_9) == GPIO_PIN_RESET; i++) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_RESET);
        HAL_Delay(1);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_SET);
        HAL_Delay(1);
        free = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_8) == GPIO_PIN_SET;
    }
    if (free) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8 | GPIO_PIN_9, GPIO_PIN_RESET);
        HAL_Delay(1);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_SET);
        HAL_Delay(1);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_SET);
        HAL_Delay(1);
    }
    free = free && HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_8) == GPIO_PIN_SET && HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_9) == GPIO_PIN_SET;
    __HAL_RCC_I2C1_FORCE_RESET();
    __HAL_RCC_I2C1_RELEASE_RESET();
    bool initialized = HAL_I2C_Init(&hi2c1) == HAL_OK;
    return free && initialized;
}
bool BMI160_Init(void) {
    uint8_t chip_id = 0;
    calibration_ok = false;
    if (!BMI160_ResetBus())
        return false;
    for (int retry = 0; retry < 5; retry++) {
        s_bmi160_i2c_addr = (0x68 << 1);
        HAL_Delay(25);
        chip_id = 0;
        BMI160_ReadReg(BMI160_REG_CHIP_ID, &chip_id, 1);
        if (chip_id != 0xD1) {
            s_bmi160_i2c_addr = (0x69 << 1);
            BMI160_ReadReg(BMI160_REG_CHIP_ID, &chip_id, 1);
        }
        if (chip_id == 0xD1) {
            break;
        }
        if (!BMI160_ResetBus())
            return false;
    }
    if (chip_id != 0xD1) {
        return false;
    }
    if (!BMI160_WriteReg(BMI160_REG_CMD, BMI160_CMD_SOFT_RESET))
        return false;
    HAL_Delay(15);
    if (!BMI160_WriteReg(BMI160_REG_CMD, BMI160_CMD_ACC_MODE_NORMAL))
        return false;
    HAL_Delay(5);
    if (!BMI160_WriteReg(BMI160_REG_CMD, BMI160_CMD_GYR_MODE_NORMAL))
        return false;
    HAL_Delay(85);
    if (!BMI160_WriteReg(BMI160_REG_GYR_RANGE, 0x00))
        return false;
    if (!BMI160_WriteReg(BMI160_REG_ACC_RANGE, 0x08))
        return false;
    if (!BMI160_WriteReg(BMI160_REG_ACC_CONF, 0x28) || !BMI160_WriteReg(BMI160_REG_GYR_CONF, 0x28))
        return false;
    uint8_t cfg[4], pmu;
    return BMI160_ReadReg(BMI160_REG_ACC_CONF, cfg, 4) && cfg[0] == 0x28 && cfg[1] == 8 && cfg[2] == 0x28 && cfg[3] == 0 && BMI160_ReadReg(0x03, &pmu, 1) && (pmu & 0x3c) == 0x14;
}
bool BMI160_Read_All(BMI160_Data_t *data) {
    uint8_t raw_buf[12];
    uint32_t started = DWT->CYCCNT;
    if (!BMI160_ReadReg(BMI160_REG_DATA_0, raw_buf, 12)) {
        if (last_error != HAL_I2C_ERROR_AF || (uint32_t)(DWT->CYCCNT - started) > SystemCoreClock / 1000000U * 750U || !BMI160_ReadTimed(BMI160_REG_DATA_0, raw_buf, 12, 1))
            return false;
        if (retry_ok < UINT16_MAX)
            retry_ok++;
    }
    int16_t gx_raw = (int16_t)(((uint16_t)raw_buf[1] << 8) | raw_buf[0]);
    int16_t gy_raw = (int16_t)(((uint16_t)raw_buf[3] << 8) | raw_buf[2]);
    int16_t gz_raw = (int16_t)(((uint16_t)raw_buf[5] << 8) | raw_buf[4]);
    int16_t ax_raw = (int16_t)(((uint16_t)raw_buf[7] << 8) | raw_buf[6]);
    int16_t ay_raw = (int16_t)(((uint16_t)raw_buf[9] << 8) | raw_buf[8]);
    int16_t az_raw = (int16_t)(((uint16_t)raw_buf[11] << 8) | raw_buf[10]);
    s_last_raw = (BMI160_RawData_t) {
        gx_raw,
        gy_raw,
        gz_raw,
        ax_raw,
        ay_raw,
        az_raw
    };
    data->gx = ((float)gx_raw * BMI160_GYRO_SCALE_2000DPS) - gyro_bias_x;
    data->gy = ((float)gy_raw * BMI160_GYRO_SCALE_2000DPS) - gyro_bias_y;
    data->gz = ((float)gz_raw * BMI160_GYRO_SCALE_2000DPS) - gyro_bias_z;
    data->ax = (float)ax_raw * BMI160_ACCEL_SCALE_8G;
    data->ay = (float)ay_raw * BMI160_ACCEL_SCALE_8G;
    data->az = (float)az_raw * BMI160_ACCEL_SCALE_8G;
    return true;
}
void BMI160_Calibrate_Gyro(uint16_t samples) {
    uint16_t valid = 0;
    float sq[3] = {0};
    bool moved = false;
    calibration_ok = false;
    float sum_x = 0.0f, sum_y = 0.0f, sum_z = 0.0f;
    uint8_t raw[12];
    for (uint16_t i = 0; i < samples; i++) {
        if (BMI160_ReadReg(BMI160_REG_DATA_0, raw, 12)) {
            int16_t gx = (int16_t)(((uint16_t)raw[1] << 8) | raw[0]);
            int16_t gy = (int16_t)(((uint16_t)raw[3] << 8) | raw[2]);
            int16_t gz = (int16_t)(((uint16_t)raw[5] << 8) | raw[4]);
            sum_x += (float)gx * BMI160_GYRO_SCALE_2000DPS;
            sum_y += (float)gy * BMI160_GYRO_SCALE_2000DPS;
            sum_z += (float)gz * BMI160_GYRO_SCALE_2000DPS;
            float rates[3] = {
                gx * BMI160_GYRO_SCALE_2000DPS,
                gy * BMI160_GYRO_SCALE_2000DPS,
                gz * BMI160_GYRO_SCALE_2000DPS
            };
            for (unsigned j = 0; j < 3; j++) {
                sq[j] += rates[j] * rates[j];
                if (fabsf(rates[j]) > 3.0f)
                    moved = true;
            }
            valid++;
        }
        HAL_Delay(10);
    }
    if (valid) {
        float means[3] = {
            sum_x / valid,
            sum_y / valid,
            sum_z / valid
        };
        calibration_ok = valid == samples && samples >= 200 && !moved;
        for (unsigned j = 0; j < 3; j++) if (sq[j] / valid - means[j] * means[j] > .04f)
            calibration_ok = false;
        if (calibration_ok) {
            gyro_bias_x = means[0];
            gyro_bias_y = means[1];
            gyro_bias_z = means[2];
        }
    }
}
void BMI160_GetLastRaw(BMI160_RawData_t *raw) {
    *raw = s_last_raw;
}
void BMI160_GetBias(float bias[3]) {
    bias[0] = gyro_bias_x;
    bias[1] = gyro_bias_y;
    bias[2] = gyro_bias_z;
}
bool BMI160_GetConfig(uint8_t config[6]) {
    config[0] = s_bmi160_i2c_addr >> 1;
    return BMI160_ReadReg(BMI160_REG_CHIP_ID, config + 1, 1) && BMI160_ReadReg(BMI160_REG_ACC_CONF, config + 2, 4);
}
