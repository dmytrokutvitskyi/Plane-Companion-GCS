#include "frame_codec.h"
#include "endian.h"
#include <math.h>
#include <stddef.h>

enum {
    kDecodeBadHeader = -1,
    kDecodeBadCrc = -2,
};

static const uint16_t kCrcTable[256] = {
    0x0000u, 0x1021u, 0x2042u, 0x3063u, 0x4084u, 0x50A5u, 0x60C6u, 0x70E7u, 0x8108u, 0x9129u,
    0xA14Au, 0xB16Bu, 0xC18Cu, 0xD1ADu, 0xE1CEu, 0xF1EFu, 0x1231u, 0x0210u, 0x3273u, 0x2252u,
    0x52B5u, 0x4294u, 0x72F7u, 0x62D6u, 0x9339u, 0x8318u, 0xB37Bu, 0xA35Au, 0xD3BDu, 0xC39Cu,
    0xF3FFu, 0xE3DEu, 0x2462u, 0x3443u, 0x0420u, 0x1401u, 0x64E6u, 0x74C7u, 0x44A4u, 0x5485u,
    0xA56Au, 0xB54Bu, 0x8528u, 0x9509u, 0xE5EEu, 0xF5CFu, 0xC5ACu, 0xD58Du, 0x3653u, 0x2672u,
    0x1611u, 0x0630u, 0x76D7u, 0x66F6u, 0x5695u, 0x46B4u, 0xB75Bu, 0xA77Au, 0x9719u, 0x8738u,
    0xF7DFu, 0xE7FEu, 0xD79Du, 0xC7BCu, 0x48C4u, 0x58E5u, 0x6886u, 0x78A7u, 0x0840u, 0x1861u,
    0x2802u, 0x3823u, 0xC9CCu, 0xD9EDu, 0xE98Eu, 0xF9AFu, 0x8948u, 0x9969u, 0xA90Au, 0xB92Bu,
    0x5AF5u, 0x4AD4u, 0x7AB7u, 0x6A96u, 0x1A71u, 0x0A50u, 0x3A33u, 0x2A12u, 0xDBFDu, 0xCBDCu,
    0xFBBFu, 0xEB9Eu, 0x9B79u, 0x8B58u, 0xBB3Bu, 0xAB1Au, 0x6CA6u, 0x7C87u, 0x4CE4u, 0x5CC5u,
    0x2C22u, 0x3C03u, 0x0C60u, 0x1C41u, 0xEDAEu, 0xFD8Fu, 0xCDECu, 0xDDCDu, 0xAD2Au, 0xBD0Bu,
    0x8D68u, 0x9D49u, 0x7E97u, 0x6EB6u, 0x5ED5u, 0x4EF4u, 0x3E13u, 0x2E32u, 0x1E51u, 0x0E70u,
    0xFF9Fu, 0xEFBEu, 0xDFDDu, 0xCFFCu, 0xBF1Bu, 0xAF3Au, 0x9F59u, 0x8F78u, 0x9188u, 0x81A9u,
    0xB1CAu, 0xA1EBu, 0xD10Cu, 0xC12Du, 0xF14Eu, 0xE16Fu, 0x1080u, 0x00A1u, 0x30C2u, 0x20E3u,
    0x5004u, 0x4025u, 0x7046u, 0x6067u, 0x83B9u, 0x9398u, 0xA3FBu, 0xB3DAu, 0xC33Du, 0xD31Cu,
    0xE37Fu, 0xF35Eu, 0x02B1u, 0x1290u, 0x22F3u, 0x32D2u, 0x4235u, 0x5214u, 0x6277u, 0x7256u,
    0xB5EAu, 0xA5CBu, 0x95A8u, 0x8589u, 0xF56Eu, 0xE54Fu, 0xD52Cu, 0xC50Du, 0x34E2u, 0x24C3u,
    0x14A0u, 0x0481u, 0x7466u, 0x6447u, 0x5424u, 0x4405u, 0xA7DBu, 0xB7FAu, 0x8799u, 0x97B8u,
    0xE75Fu, 0xF77Eu, 0xC71Du, 0xD73Cu, 0x26D3u, 0x36F2u, 0x0691u, 0x16B0u, 0x6657u, 0x7676u,
    0x4615u, 0x5634u, 0xD94Cu, 0xC96Du, 0xF90Eu, 0xE92Fu, 0x99C8u, 0x89E9u, 0xB98Au, 0xA9ABu,
    0x5844u, 0x4865u, 0x7806u, 0x6827u, 0x18C0u, 0x08E1u, 0x3882u, 0x28A3u, 0xCB7Du, 0xDB5Cu,
    0xEB3Fu, 0xFB1Eu, 0x8BF9u, 0x9BD8u, 0xABBBu, 0xBB9Au, 0x4A75u, 0x5A54u, 0x6A37u, 0x7A16u,
    0x0AF1u, 0x1AD0u, 0x2AB3u, 0x3A92u, 0xFD2Eu, 0xED0Fu, 0xDD6Cu, 0xCD4Du, 0xBDAAu, 0xAD8Bu,
    0x9DE8u, 0x8DC9u, 0x7C26u, 0x6C07u, 0x5C64u, 0x4C45u, 0x3CA2u, 0x2C83u, 0x1CE0u, 0x0CC1u,
    0xEF1Fu, 0xFF3Eu, 0xCF5Du, 0xDF7Cu, 0xAF9Bu, 0xBFBAu, 0x8FD9u, 0x9FF8u, 0x6E17u, 0x7E36u,
    0x4E55u, 0x5E74u, 0x2E93u, 0x3EB2u, 0x0ED1u, 0x1EF0u};

uint16_t crc16_ccitt_false(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFFu;
    size_t i = 0;

    if (data == NULL && len != 0u) {
        return crc;
    }

    for (i = 0; i < len; ++i) {
        crc = (uint16_t)((crc << 8) ^ kCrcTable[((crc >> 8) ^ data[i]) & 0xFFu]);
    }
    return crc;
}

int imu_frame_is_finite(const imu_frame_t* frame) {
    if (frame == NULL) {
        return 0;
    }
    return isfinite(frame->roll) && isfinite(frame->pitch) && isfinite(frame->yaw) &&
           isfinite(frame->altitude);
}

int imu_frame_encode(const imu_frame_t* in, uint8_t out[IMU_FRAME_SIZE]) {
    if (in == NULL || out == NULL) {
        return -1;
    }

    store_le16(&out[0], in->magic);
    out[2] = in->version;
    out[3] = in->msg_type;
    store_le32(&out[4], in->seq);
    store_le32(&out[8], in->ts_ms);
    store_le_f32(&out[12], in->roll);
    store_le_f32(&out[16], in->pitch);
    store_le_f32(&out[20], in->yaw);
    store_le_f32(&out[24], in->altitude);
    store_le16(&out[28], crc16_ccitt_false(out, 28u));
    return 0;
}

int imu_frame_decode(const uint8_t in[IMU_FRAME_SIZE], imu_frame_t* out) {
    if (in == NULL || out == NULL) {
        return kDecodeBadHeader;
    }

    out->magic = load_le16(&in[0]);
    out->version = in[2];
    out->msg_type = in[3];
    out->seq = load_le32(&in[4]);
    out->ts_ms = load_le32(&in[8]);
    out->roll = load_le_f32(&in[12]);
    out->pitch = load_le_f32(&in[16]);
    out->yaw = load_le_f32(&in[20]);
    out->altitude = load_le_f32(&in[24]);
    out->crc16 = load_le16(&in[28]);

    if (out->magic != IMU_MAGIC || out->version != IMU_VERSION || out->msg_type != IMU_MSG_TYPE) {
        return kDecodeBadHeader;
    }
    if (out->crc16 != crc16_ccitt_false(in, 28u)) {
        return kDecodeBadCrc;
    }
    return 0;
}

void imu_parser_init(imu_parser_t* parser) {
    if (parser == NULL) {
        return;
    }
    ring_buffer_init(&parser->rb);
    parser->stats.crc_errors = 0;
    parser->stats.dropped_bytes = 0;
    parser->stats.frames_ok = 0;
    parser->stats.invalid_measurements = 0;
    parser->locked = 0;
}

int imu_parser_feed(imu_parser_t* parser, const uint8_t* data, size_t len) {
    size_t written = 0;

    if (parser == NULL || (data == NULL && len != 0u)) {
        return -1;
    }
    written = ring_buffer_write(&parser->rb, data, len);
    if (parser->locked != 0u) {
        parser->stats.dropped_bytes += (uint32_t)(len - written);
    }
    return 0;
}

int imu_parser_next(imu_parser_t* parser, imu_frame_t* out) {
    uint8_t raw[IMU_FRAME_SIZE];

    if (parser == NULL || out == NULL) {
        return 0;
    }

    while (ring_buffer_count(&parser->rb) >= 2u) {
        uint8_t magic_raw[2];
        uint16_t magic = 0;
        int decoded = 0;

        if (ring_buffer_copy(&parser->rb, 0, magic_raw, 2u) != 0) {
            return 0;
        }
        magic = load_le16(magic_raw);
        if (magic != IMU_MAGIC) {
            ring_buffer_drop(&parser->rb, 1);
            if (parser->locked != 0u) {
                parser->stats.dropped_bytes += 1u;
            }
            continue;
        }
        if (ring_buffer_count(&parser->rb) < IMU_FRAME_SIZE) {
            return 0;
        }
        if (ring_buffer_copy(&parser->rb, 0, raw, IMU_FRAME_SIZE) != 0) {
            return 0;
        }
        decoded = imu_frame_decode(raw, out);
        if (decoded != 0) {
            if (decoded == kDecodeBadCrc) {
                parser->stats.crc_errors += 1u;
            }
            ring_buffer_drop(&parser->rb, 1);
            parser->stats.dropped_bytes += 1u;
            continue;
        }
        ring_buffer_drop(&parser->rb, IMU_FRAME_SIZE);
        if (!imu_frame_is_finite(out)) {
            parser->stats.invalid_measurements += 1u;
            return -1;
        }
        parser->stats.frames_ok += 1u;
        parser->locked = 1u;
        return 1;
    }
    return 0;
}
