#ifndef C_PARSER_ENDIAN_H
#define C_PARSER_ENDIAN_H

#include <stdint.h>
#include <string.h>

static inline uint16_t load_le16(const uint8_t* p) {
    return (uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8);
}

static inline uint32_t load_le32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline float load_le_f32(const uint8_t* p) {
    uint32_t bits = load_le32(p);
    float value = 0.0f;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static inline void store_le16(uint8_t* p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static inline void store_le32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static inline void store_le_f32(uint8_t* p, float value) {
    uint32_t bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    store_le32(p, bits);
}

#endif
