#ifndef COMPANION_BUS_CODEC_H
#define COMPANION_BUS_CODEC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { BUS_SPI_MAGIC = 0x53, BUS_I2C_MAGIC = 0x49, BUS_SPI_MAX = 64, BUS_I2C_MAX = 32 };

int bus_spi_pack_req(const uint8_t* tx, uint16_t len, uint8_t* out, size_t out_len);
int bus_spi_unpack_req(const uint8_t* in, size_t in_len, uint8_t* tx, uint16_t* len);
int bus_spi_pack_rsp(const uint8_t* rx, uint16_t len, uint8_t* out, size_t out_len);
int bus_spi_unpack_rsp(const uint8_t* in, size_t in_len, uint8_t* rx, uint16_t* len);

int bus_i2c_pack_req(uint8_t addr, const uint8_t* wr, uint8_t wr_len, uint8_t rd_len, uint8_t* out,
                     size_t out_len);
int bus_i2c_unpack_req(const uint8_t* in, size_t in_len, uint8_t* addr, uint8_t* wr,
                       uint8_t* wr_len, uint8_t* rd_len);
int bus_i2c_pack_rsp(uint8_t status, const uint8_t* rd, uint8_t rd_len, uint8_t* out,
                     size_t out_len);
int bus_i2c_unpack_rsp(const uint8_t* in, size_t in_len, uint8_t* status, uint8_t* rd,
                       uint8_t* rd_len);

#ifdef __cplusplus
}
#endif

#endif
