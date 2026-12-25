#include "frame.h"

static uint16_t crc16(const uint8_t* data, uint32_t len) {
    uint16_t crc = 0xFFFFu;
    uint32_t i = 0;
    uint32_t bit = 0;
    for (i = 0; i < len; ++i) {
        crc ^= (uint16_t)data[i] << 8;
        for (bit = 0; bit < 8u; ++bit) {
            if ((crc & 0x8000u) != 0u) {
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

static void store_le16(uint8_t* p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void store_le32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void store_f32(uint8_t* p, float value) {
    union {
        float f;
        uint32_t u;
    } bits;
    bits.f = value;
    store_le32(p, bits.u);
}

void frame_encode(uint32_t seq, uint32_t ts_ms, float roll, float pitch, float yaw, float altitude,
                  uint8_t out[30]) {
    uint16_t crc = 0;
    store_le16(out + 0, 0xAA55u);
    out[2] = 1u;
    out[3] = 1u;
    store_le32(out + 4, seq);
    store_le32(out + 8, ts_ms);
    store_f32(out + 12, roll);
    store_f32(out + 16, pitch);
    store_f32(out + 20, yaw);
    store_f32(out + 24, altitude);
    crc = crc16(out, 28u);
    store_le16(out + 28, crc);
}
