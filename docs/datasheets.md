# Datasheet notes

The companion keeps UART as the flight source. In parallel it reads an ICM-42688-P over SPI and a BMP390 over I2C, then publishes pressure, barometric altitude, and WHO_AM_I.

The SPI and I2C paths follow public sensor datasheets. The stand has no physical IMU or barometer, so `tools/sensor_sim.py` implements the same register maps.

## ICM-42688-P

Source: TDK InvenSense DS-000347.

- `WHO_AM_I` is register `0x75` and reads `0x47`.
- SPI read sets bit 7 of the first byte. SPI mode is 0, MSB first.
- `PWR_MGMT0` is register `0x4E`. Low-noise accel and gyro use `0x0F`.
- Sensor data starts at `TEMP_DATA1` `0x1D`. Accel is at `0x1F`, gyro at `0x25`. Words are big-endian.
- Default full scale is ±16 g and ±2000 dps: 2048 LSB/g and 16.4 LSB/(°/s).

## BMP390

Source: Bosch Sensortec BST-BMP390-DS002.

- I2C address is `0x76`.
- `CHIP_ID` is register `0x00` and reads `0x60`.
- NVM coefficients start at `0x31`.
- Pressure and temperature are a 6-byte burst from `0x04`.
- Normal mode with pressure and temperature enabled is `PWR_CTRL = 0x33`.
- Compensation uses the floating-point appendix of the datasheet.
