#ifndef COMPANION_BMP390_H
#define COMPANION_BMP390_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    BMP390_I2C_ADDR = 0x76,
    BMP390_CHIP_ID_REG = 0x00,
    BMP390_CHIP_ID_VALUE = 0x60,
    BMP390_STATUS_REG = 0x03,
    BMP390_DATA_REG = 0x04,
    BMP390_PWR_CTRL = 0x1B,
    BMP390_DRDY_MASK = 0x60,
    BMP390_NVM_START = 0x31,
    BMP390_NVM_LEN = 21,
    BMP390_PWR_NORMAL = 0x33
};

typedef struct {
    float par_t1;
    float par_t2;
    float par_t3;
    float par_p1;
    float par_p2;
    float par_p3;
    float par_p4;
    float par_p5;
    float par_p6;
    float par_p7;
    float par_p8;
    float par_p9;
    float par_p10;
    float par_p11;
    float t_lin;
} bmp390_calib_t;

typedef struct {
    float temperature_c;
    float pressure_pa;
    float altitude_m;
} bmp390_sample_t;

int bmp390_parse_nvm(const uint8_t nvm[BMP390_NVM_LEN], bmp390_calib_t* calib);
int bmp390_compensate(const uint8_t raw[6], bmp390_calib_t* calib, bmp390_sample_t* out);
float bmp390_altitude_m(float pressure_pa);

#ifdef __cplusplus
}
#endif

#endif
