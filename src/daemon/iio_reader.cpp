#include "iio_reader.hpp"
#include "runtime.hpp"
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>

namespace {

UniqueFd open_channel(const char* dir, const char* name) {
    char path[kPathMax];
    std::snprintf(path, sizeof(path), "%s/%s", dir, name);
    return UniqueFd(::open(path, O_RDONLY | O_CLOEXEC));
}

} // namespace

IioReader::IioReader(const char* dir) {
    copy_cstr(dir_, sizeof(dir_), dir == nullptr ? "" : dir);
    if (enabled()) {
        (void)open_channels();
    }
}

bool IioReader::open_channels() {
    roll_fd_ = open_channel(dir_, "in_roll_raw");
    pitch_fd_ = open_channel(dir_, "in_pitch_raw");
    yaw_fd_ = open_channel(dir_, "in_yaw_raw");
    altitude_fd_ = open_channel(dir_, "in_altitude_raw");
    return roll_fd_ && pitch_fd_ && yaw_fd_ && altitude_fd_;
}

bool IioReader::read_milli(const UniqueFd& fd, float* value) const {
    char buf[32];
    char* end = nullptr;
    ssize_t n = 0;
    long raw = 0;

    if (!fd || value == nullptr) {
        return false;
    }
    if (lseek(fd.get(), 0, SEEK_SET) < 0) {
        return false;
    }
    n = read(fd.get(), buf, sizeof(buf) - 1u);
    if (n <= 0) {
        return false;
    }
    buf[n] = '\0';
    raw = std::strtol(buf, &end, 10);
    if (end == buf) {
        return false;
    }
    *value = static_cast<float>(raw) * 0.001f;
    return true;
}

bool IioReader::read_sample(imu_frame_t* out) {
    if (!enabled() || out == nullptr) {
        return false;
    }
    if ((!roll_fd_ || !pitch_fd_ || !yaw_fd_ || !altitude_fd_) && !open_channels()) {
        return false;
    }
    if (!read_milli(roll_fd_, &out->roll) || !read_milli(pitch_fd_, &out->pitch) ||
        !read_milli(yaw_fd_, &out->yaw) || !read_milli(altitude_fd_, &out->altitude)) {
        return false;
    }
    out->magic = IMU_MAGIC;
    out->version = IMU_VERSION;
    out->msg_type = IMU_MSG_TYPE;
    out->seq = seq_++;
    out->ts_ms = static_cast<uint32_t>(monotonic_ms());
    out->crc16 = 0;
    return imu_frame_is_finite(out) != 0;
}
