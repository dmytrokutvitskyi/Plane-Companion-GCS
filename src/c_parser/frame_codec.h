#ifndef C_PARSER_FRAME_CODEC_H
#define C_PARSER_FRAME_CODEC_H

#include "ring_buffer.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define IMU_FRAME_SIZE 30u
#define IMU_MAGIC 0xAA55u
#define IMU_VERSION 0x01u
#define IMU_MSG_TYPE 0x01u

typedef struct {
    uint16_t magic;
    uint8_t version;
    uint8_t msg_type;
    uint32_t seq;
    uint32_t ts_ms;
    float roll;
    float pitch;
    float yaw;
    float altitude;
    uint16_t crc16;
} imu_frame_t;

typedef struct {
    uint32_t crc_errors;
    uint32_t dropped_bytes;
    uint32_t frames_ok;
    uint32_t invalid_measurements;
} imu_parser_stats_t;

typedef struct {
    ring_buffer_t rb;
    imu_parser_stats_t stats;
    uint8_t locked;
} imu_parser_t;

uint16_t crc16_ccitt_false(const uint8_t* data, size_t len);
int imu_frame_encode(const imu_frame_t* in, uint8_t out[IMU_FRAME_SIZE]);
int imu_frame_decode(const uint8_t in[IMU_FRAME_SIZE], imu_frame_t* out);
int imu_frame_is_finite(const imu_frame_t* frame);

void imu_parser_init(imu_parser_t* parser);
int imu_parser_feed(imu_parser_t* parser, const uint8_t* data, size_t len);
int imu_parser_next(imu_parser_t* parser, imu_frame_t* out);

#ifdef __cplusplus
}
#endif

#endif
