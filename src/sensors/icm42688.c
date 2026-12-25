#include "icm42688.h"

int16_t icm42688_be16(const uint8_t* p) {
    return (int16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

int icm42688_decode_sample(const uint8_t raw[14], icm42688_sample_t* out) {
    if (raw == 0 || out == 0) {
        return -1;
    }
    out->temp_c = ((float)icm42688_be16(raw) / 132.48f) + 25.0f;
    out->accel_x_g = (float)icm42688_be16(raw + 2) / 2048.0f;
    out->accel_y_g = (float)icm42688_be16(raw + 4) / 2048.0f;
    out->accel_z_g = (float)icm42688_be16(raw + 6) / 2048.0f;
    out->gyro_x_dps = (float)icm42688_be16(raw + 8) / 16.4f;
    out->gyro_y_dps = (float)icm42688_be16(raw + 10) / 16.4f;
    out->gyro_z_dps = (float)icm42688_be16(raw + 12) / 16.4f;
    return 0;
}
