#ifndef COMPANION_ICM42688_H
#define COMPANION_ICM42688_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    ICM42688_WHOAMI_REG = 0x75,
    ICM42688_WHOAMI_VALUE = 0x47,
    ICM42688_PWR_MGMT0 = 0x4E,
    ICM42688_TEMP_DATA1 = 0x1D,
    ICM42688_ACCEL_DATA_X1 = 0x1F,
    ICM42688_GYRO_DATA_X1 = 0x25,
    ICM42688_SPI_READ = 0x80,
    ICM42688_PWR_LN = 0x0F
};

typedef struct {
    float accel_x_g;
    float accel_y_g;
    float accel_z_g;
    float gyro_x_dps;
    float gyro_y_dps;
    float gyro_z_dps;
    float temp_c;
} icm42688_sample_t;

int icm42688_decode_sample(const uint8_t raw[14], icm42688_sample_t* out);
int16_t icm42688_be16(const uint8_t* p);

#ifdef __cplusplus
}
#endif

#endif
