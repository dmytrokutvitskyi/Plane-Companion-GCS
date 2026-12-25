#include "bus_codec.h"
#include <string.h>

static void store_le16(uint8_t* p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static uint16_t load_le16(const uint8_t* p) {
    return (uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8);
}

int bus_spi_pack_req(const uint8_t* tx, uint16_t len, uint8_t* out, size_t out_len) {
    if (tx == NULL || out == NULL || len == 0u || len > BUS_SPI_MAX || out_len < (size_t)len + 3u) {
        return -1;
    }
    out[0] = BUS_SPI_MAGIC;
    store_le16(out + 1, len);
    memcpy(out + 3, tx, len);
    return (int)len + 3;
}

int bus_spi_unpack_req(const uint8_t* in, size_t in_len, uint8_t* tx, uint16_t* len) {
    uint16_t n = 0;
    if (in == NULL || tx == NULL || len == NULL || in_len < 3u || in[0] != BUS_SPI_MAGIC) {
        return -1;
    }
    n = load_le16(in + 1);
    if (n == 0u || n > BUS_SPI_MAX || in_len < (size_t)n + 3u) {
        return -1;
    }
    memcpy(tx, in + 3, n);
    *len = n;
    return 0;
}

int bus_spi_pack_rsp(const uint8_t* rx, uint16_t len, uint8_t* out, size_t out_len) {
    return bus_spi_pack_req(rx, len, out, out_len);
}

int bus_spi_unpack_rsp(const uint8_t* in, size_t in_len, uint8_t* rx, uint16_t* len) {
    return bus_spi_unpack_req(in, in_len, rx, len);
}

int bus_i2c_pack_req(uint8_t addr, const uint8_t* wr, uint8_t wr_len, uint8_t rd_len, uint8_t* out,
                     size_t out_len) {
    if (out == NULL || wr_len > BUS_I2C_MAX || rd_len > BUS_I2C_MAX ||
        out_len < (size_t)wr_len + 4u) {
        return -1;
    }
    if (wr_len > 0u && wr == NULL) {
        return -1;
    }
    out[0] = BUS_I2C_MAGIC;
    out[1] = addr;
    out[2] = wr_len;
    out[3] = rd_len;
    if (wr_len > 0u) {
        memcpy(out + 4, wr, wr_len);
    }
    return (int)wr_len + 4;
}

int bus_i2c_unpack_req(const uint8_t* in, size_t in_len, uint8_t* addr, uint8_t* wr,
                       uint8_t* wr_len, uint8_t* rd_len) {
    if (in == NULL || addr == NULL || wr_len == NULL || rd_len == NULL || in_len < 4u ||
        in[0] != BUS_I2C_MAGIC) {
        return -1;
    }
    if (in[2] > BUS_I2C_MAX || in[3] > BUS_I2C_MAX || in_len < (size_t)in[2] + 4u) {
        return -1;
    }
    if (in[2] > 0u && wr == NULL) {
        return -1;
    }
    *addr = in[1];
    *wr_len = in[2];
    *rd_len = in[3];
    if (in[2] > 0u) {
        memcpy(wr, in + 4, in[2]);
    }
    return 0;
}

int bus_i2c_pack_rsp(uint8_t status, const uint8_t* rd, uint8_t rd_len, uint8_t* out,
                     size_t out_len) {
    if (out == NULL || rd_len > BUS_I2C_MAX || out_len < (size_t)rd_len + 3u) {
        return -1;
    }
    if (rd_len > 0u && rd == NULL) {
        return -1;
    }
    out[0] = BUS_I2C_MAGIC;
    out[1] = status;
    out[2] = rd_len;
    if (rd_len > 0u) {
        memcpy(out + 3, rd, rd_len);
    }
    return (int)rd_len + 3;
}

int bus_i2c_unpack_rsp(const uint8_t* in, size_t in_len, uint8_t* status, uint8_t* rd,
                       uint8_t* rd_len) {
    if (in == NULL || status == NULL || rd_len == NULL || in_len < 3u || in[0] != BUS_I2C_MAGIC) {
        return -1;
    }
    if (in[2] > BUS_I2C_MAX || in_len < (size_t)in[2] + 3u) {
        return -1;
    }
    if (in[2] > 0u && rd == NULL) {
        return -1;
    }
    *status = in[1];
    *rd_len = in[2];
    if (in[2] > 0u) {
        memcpy(rd, in + 3, in[2]);
    }
    return 0;
}
