#ifndef COMPANION_IIO_READER_HPP
#define COMPANION_IIO_READER_HPP

#include "frame_codec.h"
#include "unique_fd.hpp"
#include <cstdint>

class IioReader {
  public:
    explicit IioReader(const char* dir);
    bool enabled() const {
        return dir_[0] != '\0';
    }
    bool read_sample(imu_frame_t* out);

  private:
    bool open_channels();
    bool read_milli(const UniqueFd& fd, float* value) const;

    char dir_[256];
    UniqueFd roll_fd_;
    UniqueFd pitch_fd_;
    UniqueFd yaw_fd_;
    UniqueFd altitude_fd_;
    uint32_t seq_{0};
};

#endif
