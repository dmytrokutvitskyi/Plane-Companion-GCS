#include "frame_codec.h"
#include <stddef.h>
#include <stdint.h>

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    imu_parser_t parser;
    imu_frame_t frame;
    int rc;

    imu_parser_init(&parser);
    imu_parser_feed(&parser, data, size);
    do {
        rc = imu_parser_next(&parser, &frame);
    } while (rc != 0);
    return 0;
}
