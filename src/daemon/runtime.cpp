#include "runtime.hpp"
#include <cstdlib>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>

void TelemetryRing::push(const TelemetrySample& sample) {
    data_[head_] = sample;
    head_ = (head_ + 1u) % kTelemetryRing;
    if (count_ < kTelemetryRing) {
        count_ += 1u;
    } else {
        tail_ = (tail_ + 1u) % kTelemetryRing;
    }
}

bool TelemetryRing::pop(TelemetrySample* out) {
    if (out == nullptr || count_ == 0u) {
        return false;
    }
    *out = data_[tail_];
    tail_ = (tail_ + 1u) % kTelemetryRing;
    count_ -= 1u;
    return true;
}

uint64_t monotonic_ms() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000u + static_cast<uint64_t>(ts.tv_nsec) / 1000000u;
}

int set_nonblock(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) {
        return -1;
    }
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

const char* env_or(const char* name, const char* fallback) {
    const char* value = std::getenv(name);
    if (value == nullptr || value[0] == '\0') {
        return fallback;
    }
    return value;
}

void copy_cstr(char* dst, std::size_t dst_len, const char* src) {
    std::size_t i = 0;

    if (dst == nullptr || dst_len == 0u) {
        return;
    }
    if (src != nullptr) {
        for (; i + 1u < dst_len && src[i] != '\0'; ++i) {
            dst[i] = src[i];
        }
    }
    dst[i] = '\0';
}
