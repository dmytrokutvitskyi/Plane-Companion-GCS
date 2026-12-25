#include "frame_codec.h"
#include "ring_buffer.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <gtest/gtest.h>
#include <limits>

namespace {

imu_frame_t make_frame(uint32_t seq) {
    imu_frame_t frame{};
    frame.magic = IMU_MAGIC;
    frame.version = IMU_VERSION;
    frame.msg_type = IMU_MSG_TYPE;
    frame.seq = seq;
    frame.ts_ms = seq * 20u;
    frame.roll = 1.5f;
    frame.pitch = -2.25f;
    frame.yaw = 90.0f;
    frame.altitude = 12.0f;
    return frame;
}

} // namespace

TEST(Crc, CheckValue) {
    const uint8_t data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    EXPECT_EQ(crc16_ccitt_false(data, sizeof(data)), 0x29B1);
}

TEST(Frame, RoundTrip) {
    imu_frame_t in = make_frame(7);
    uint8_t raw[IMU_FRAME_SIZE];
    imu_frame_t out{};
    ASSERT_EQ(imu_frame_encode(&in, raw), 0);
    ASSERT_EQ(imu_frame_decode(raw, &out), 0);
    EXPECT_EQ(out.seq, 7u);
    EXPECT_FLOAT_EQ(out.roll, 1.5f);
    EXPECT_FLOAT_EQ(out.altitude, 12.0f);
}

TEST(Frame, BadCrc) {
    imu_frame_t in = make_frame(1);
    uint8_t raw[IMU_FRAME_SIZE];
    imu_frame_t out{};
    ASSERT_EQ(imu_frame_encode(&in, raw), 0);
    raw[28] ^= 0xFFu;
    EXPECT_EQ(imu_frame_decode(raw, &out), -2);
}

TEST(Frame, BadMagic) {
    imu_frame_t in = make_frame(2);
    uint8_t raw[IMU_FRAME_SIZE];
    imu_frame_t out{};
    ASSERT_EQ(imu_frame_encode(&in, raw), 0);
    raw[0] = 0x00;
    raw[1] = 0x00;
    EXPECT_EQ(imu_frame_decode(raw, &out), -1);
}

TEST(Parser, GarbageThenValid) {
    imu_parser_t parser;
    imu_frame_t in = make_frame(3);
    imu_frame_t out{};
    uint8_t raw[IMU_FRAME_SIZE];
    const uint8_t garbage[] = {0x00, 0x11, 0x22, 0xAA};

    imu_parser_init(&parser);
    ASSERT_EQ(imu_frame_encode(&in, raw), 0);
    imu_parser_feed(&parser, garbage, sizeof(garbage));
    imu_parser_feed(&parser, raw, IMU_FRAME_SIZE);
    EXPECT_EQ(imu_parser_next(&parser, &out), 1);
    EXPECT_EQ(out.seq, 3u);
    EXPECT_EQ(parser.stats.dropped_bytes, 0u);
}

TEST(Parser, DropAfterLock) {
    imu_parser_t parser;
    imu_frame_t in = make_frame(5);
    imu_frame_t out{};
    uint8_t raw[IMU_FRAME_SIZE];
    const uint8_t garbage[] = {0x00, 0x11};

    imu_parser_init(&parser);
    ASSERT_EQ(imu_frame_encode(&in, raw), 0);
    imu_parser_feed(&parser, raw, IMU_FRAME_SIZE);
    ASSERT_EQ(imu_parser_next(&parser, &out), 1);
    imu_parser_feed(&parser, garbage, sizeof(garbage));
    imu_parser_feed(&parser, raw, IMU_FRAME_SIZE);
    EXPECT_EQ(imu_parser_next(&parser, &out), 1);
    EXPECT_GT(parser.stats.dropped_bytes, 0u);
}

TEST(Parser, TruncatedThenComplete) {
    imu_parser_t parser;
    imu_frame_t in = make_frame(4);
    imu_frame_t out{};
    uint8_t raw[IMU_FRAME_SIZE];

    imu_parser_init(&parser);
    ASSERT_EQ(imu_frame_encode(&in, raw), 0);
    imu_parser_feed(&parser, raw, 10);
    EXPECT_EQ(imu_parser_next(&parser, &out), 0);
    imu_parser_feed(&parser, raw + 10, IMU_FRAME_SIZE - 10);
    EXPECT_EQ(imu_parser_next(&parser, &out), 1);
    EXPECT_EQ(out.seq, 4u);
}

TEST(Parser, NanIsInvalid) {
    imu_parser_t parser;
    imu_frame_t in = make_frame(5);
    imu_frame_t out{};
    uint8_t raw[IMU_FRAME_SIZE];

    in.altitude = std::numeric_limits<float>::quiet_NaN();
    imu_parser_init(&parser);
    ASSERT_EQ(imu_frame_encode(&in, raw), 0);
    imu_parser_feed(&parser, raw, IMU_FRAME_SIZE);
    EXPECT_EQ(imu_parser_next(&parser, &out), -1);
    EXPECT_EQ(parser.stats.invalid_measurements, 1u);
}

TEST(Api, NullRejected) {
    imu_frame_t frame{};
    uint8_t raw[IMU_FRAME_SIZE]{};
    EXPECT_EQ(imu_frame_encode(nullptr, raw), -1);
    EXPECT_EQ(imu_frame_decode(raw, nullptr), -1);
    EXPECT_EQ(imu_frame_is_finite(nullptr), 0);
    imu_parser_init(nullptr);
    EXPECT_EQ(imu_parser_feed(nullptr, raw, IMU_FRAME_SIZE), -1);
    EXPECT_EQ(imu_parser_next(nullptr, &frame), 0);
}

TEST(Parser, CrcErrorCounted) {
    imu_parser_t parser;
    imu_frame_t in = make_frame(6);
    imu_frame_t out{};
    uint8_t raw[IMU_FRAME_SIZE];

    imu_parser_init(&parser);
    ASSERT_EQ(imu_frame_encode(&in, raw), 0);
    raw[28] ^= 0xFFu;
    imu_parser_feed(&parser, raw, IMU_FRAME_SIZE);
    EXPECT_EQ(imu_parser_next(&parser, &out), 0);
    EXPECT_EQ(parser.stats.crc_errors, 1u);
    EXPECT_EQ(parser.stats.frames_ok, 0u);
}

TEST(Parser, BadVersionIsNotCrcError) {
    imu_parser_t parser;
    imu_frame_t in = make_frame(8);
    imu_frame_t out{};
    uint8_t raw[IMU_FRAME_SIZE];

    imu_parser_init(&parser);
    ASSERT_EQ(imu_frame_encode(&in, raw), 0);
    raw[2] = 0x02;
    {
        uint16_t crc = crc16_ccitt_false(raw, 28u);
        raw[28] = static_cast<uint8_t>(crc & 0xFFu);
        raw[29] = static_cast<uint8_t>((crc >> 8) & 0xFFu);
    }
    imu_parser_feed(&parser, raw, IMU_FRAME_SIZE);
    EXPECT_EQ(imu_parser_next(&parser, &out), 0);
    EXPECT_EQ(parser.stats.crc_errors, 0u);
    EXPECT_GT(parser.stats.dropped_bytes, 0u);
}

TEST(Ring, WriteWrap) {
    ring_buffer_t rb;
    uint8_t out[8]{};
    const uint8_t in[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    ring_buffer_init(&rb);
    for (uint32_t i = 0; i < RING_BUFFER_CAPACITY - 4u; ++i) {
        ASSERT_EQ(ring_buffer_push(&rb, 0), 0);
    }
    ring_buffer_drop(&rb, RING_BUFFER_CAPACITY - 4u);
    ASSERT_EQ(ring_buffer_write(&rb, in, sizeof(in)), sizeof(in));
    ASSERT_EQ(ring_buffer_copy(&rb, 0, out, 8), 0);
    for (uint8_t i = 0; i < 8; ++i) {
        EXPECT_EQ(out[i], static_cast<uint8_t>(i + 1u));
    }
}

TEST(Ring, CopyWrap) {
    ring_buffer_t rb;
    uint8_t out[8]{};
    ring_buffer_init(&rb);
    for (uint32_t i = 0; i < RING_BUFFER_CAPACITY - 4u; ++i) {
        ASSERT_EQ(ring_buffer_push(&rb, 0), 0);
    }
    ring_buffer_drop(&rb, RING_BUFFER_CAPACITY - 4u);
    for (uint8_t i = 1; i <= 8; ++i) {
        ASSERT_EQ(ring_buffer_push(&rb, i), 0);
    }
    ASSERT_EQ(ring_buffer_copy(&rb, 0, out, 8), 0);
    for (uint8_t i = 0; i < 8; ++i) {
        EXPECT_EQ(out[i], static_cast<uint8_t>(i + 1u));
    }
}

TEST(Ring, Wrap) {
    ring_buffer_t rb;
    uint8_t value = 0;
    ring_buffer_init(&rb);
    for (uint32_t i = 0; i < RING_BUFFER_CAPACITY; ++i) {
        ASSERT_EQ(ring_buffer_push(&rb, static_cast<uint8_t>(i)), 0);
    }
    EXPECT_EQ(ring_buffer_push(&rb, 1), -1);
    for (uint32_t i = 0; i < 16; ++i) {
        ASSERT_EQ(ring_buffer_pop(&rb, &value), 0);
        EXPECT_EQ(value, static_cast<uint8_t>(i));
    }
    for (uint32_t i = 0; i < 16; ++i) {
        ASSERT_EQ(ring_buffer_push(&rb, static_cast<uint8_t>(100 + i)), 0);
    }
    EXPECT_EQ(ring_buffer_count(&rb), RING_BUFFER_CAPACITY);
}
