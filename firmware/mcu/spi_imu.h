#ifndef COMPANION_MCU_SPI_IMU_H
#define COMPANION_MCU_SPI_IMU_H

#include <stdint.h>

void spi_imu_init(void);
void spi_imu_set_sample(int16_t ax, int16_t ay, int16_t az, int16_t gz);
void spi_imu_cs(int selected);
uint8_t spi_imu_transfer(uint8_t mosi);
void spi_imu_write_data(uint8_t value);
int spi_imu_read_whoami(void);

#endif
