#include "bmp390.h"
#include <math.h>

static uint16_t load_u16(const uint8_t* p) {
    return (uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8);
}

static int16_t load_s16(const uint8_t* p) {
    return (int16_t)load_u16(p);
}

static uint32_t load_u24(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16);
}

int bmp390_parse_nvm(const uint8_t nvm[BMP390_NVM_LEN], bmp390_calib_t* calib) {
    if (nvm == 0 || calib == 0) {
        return -1;
    }
    calib->par_t1 = (float)load_u16(nvm + 0) / 0.00390625f;
    calib->par_t2 = (float)load_u16(nvm + 2) / 1073741824.0f;
    calib->par_t3 = (float)(int8_t)nvm[4] / 281474976710656.0f;
    calib->par_p1 = (float)(load_s16(nvm + 5) - 16384) / 1048576.0f;
    calib->par_p2 = (float)(load_s16(nvm + 7) - 16384) / 536870912.0f;
    calib->par_p3 = (float)(int8_t)nvm[9] / 4294967296.0f;
    calib->par_p4 = (float)(int8_t)nvm[10] / 137438953472.0f;
    calib->par_p5 = (float)load_u16(nvm + 11) * 8.0f;
    calib->par_p6 = (float)load_u16(nvm + 13) / 64.0f;
    calib->par_p7 = (float)(int8_t)nvm[15] / 256.0f;
    calib->par_p8 = (float)(int8_t)nvm[16] / 32768.0f;
    calib->par_p9 = (float)load_s16(nvm + 17) / 281474976710656.0f;
    calib->par_p10 = (float)(int8_t)nvm[19] / 281474976710656.0f;
    calib->par_p11 = (float)(int8_t)nvm[20] / 36893488147419103232.0f;
    calib->t_lin = 0.0f;
    return 0;
}

int bmp390_compensate(const uint8_t raw[6], bmp390_calib_t* calib, bmp390_sample_t* out) {
    uint32_t uncomp_press = 0;
    uint32_t uncomp_temp = 0;
    float partial_data1 = 0.0f;
    float partial_data2 = 0.0f;
    float partial_data3 = 0.0f;
    float partial_data4 = 0.0f;
    float partial_out1 = 0.0f;
    float partial_out2 = 0.0f;

    if (raw == 0 || calib == 0 || out == 0) {
        return -1;
    }
    uncomp_press = load_u24(raw);
    uncomp_temp = load_u24(raw + 3);
    partial_data1 = (float)uncomp_temp - calib->par_t1;
    partial_data2 = partial_data1 * calib->par_t2;
    calib->t_lin = partial_data2 + (partial_data1 * partial_data1) * calib->par_t3;
    out->temperature_c = calib->t_lin;

    partial_data1 = calib->par_p6 * calib->t_lin;
    partial_data2 = calib->par_p7 * (calib->t_lin * calib->t_lin);
    partial_data3 = calib->par_p8 * (calib->t_lin * calib->t_lin * calib->t_lin);
    partial_out1 = calib->par_p5 + partial_data1 + partial_data2 + partial_data3;
    partial_data1 = calib->par_p2 * calib->t_lin;
    partial_data2 = calib->par_p3 * (calib->t_lin * calib->t_lin);
    partial_data3 = calib->par_p4 * (calib->t_lin * calib->t_lin * calib->t_lin);
    partial_out2 =
        (float)uncomp_press * (calib->par_p1 + partial_data1 + partial_data2 + partial_data3);
    partial_data1 = (float)uncomp_press * (float)uncomp_press;
    partial_data2 = calib->par_p9 + calib->par_p10 * calib->t_lin;
    partial_data3 = partial_data1 * partial_data2;
    partial_data4 =
        partial_data3 +
        ((float)uncomp_press * (float)uncomp_press * (float)uncomp_press) * calib->par_p11;
    out->pressure_pa = partial_out1 + partial_out2 + partial_data4;
    out->altitude_m = bmp390_altitude_m(out->pressure_pa);
    return 0;
}

float bmp390_altitude_m(float pressure_pa) {
    if (pressure_pa <= 0.0f) {
        return 0.0f;
    }
    return 44330.0f * (1.0f - powf(pressure_pa / 101325.0f, 0.190294957f));
}
