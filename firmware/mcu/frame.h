#ifndef COMPANION_MCU_FRAME_H
#define COMPANION_MCU_FRAME_H

#include <stdint.h>

void frame_encode(uint32_t seq, uint32_t ts_ms, float roll, float pitch, float yaw, float altitude,
                  uint8_t out[30]);

#endif
