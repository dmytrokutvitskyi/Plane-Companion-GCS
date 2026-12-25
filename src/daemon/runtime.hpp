#ifndef COMPANION_RUNTIME_HPP
#define COMPANION_RUNTIME_HPP

#include "frame_codec.h"
#include "ipc.hpp"
#include "state_machine.hpp"
#include <cstddef>
#include <cstdint>

inline constexpr std::size_t kTelemetryRing = 128;
inline constexpr std::size_t kPathMax = 256;

struct TelemetrySample {
    imu_frame_t frame;
    CompanionState state;
    uint32_t crc_errors;
    uint32_t dropped_frames;
    uint32_t uptime_s;
    char slot[4];
    float hz;
    float pressure_pa;
    float baro_altitude_m;
    float baro_temp_c;
    uint8_t spi_whoami;
    bool baro_ok;
    bool spi_ok;
};

class TelemetryRing {
  public:
    void push(const TelemetrySample& sample);
    bool pop(TelemetrySample* out);
    std::size_t size() const {
        return count_;
    }

  private:
    TelemetrySample data_[kTelemetryRing]{};
    std::size_t head_{0};
    std::size_t tail_{0};
    std::size_t count_{0};
};

uint64_t monotonic_ms();
int set_nonblock(int fd);
const char* env_or(const char* name, const char* fallback);
void copy_cstr(char* dst, std::size_t dst_len, const char* src);

#endif
