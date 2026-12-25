#ifndef COMPANION_BARO_I2C_HPP
#define COMPANION_BARO_I2C_HPP

#include "bmp390.h"
#include "i2c_bus.hpp"
#include <cstddef>
#include <cstdint>

class BaroI2c {
  public:
    bool open(const char* path);
    void close();
    bool read(bmp390_sample_t* sample);
    bool ready() const {
        return ready_;
    }

  private:
    bool read_reg(uint8_t reg, uint8_t* data, std::size_t len);
    bool write_reg(uint8_t reg, uint8_t value);

    I2cBus bus_;
    bmp390_calib_t calib_{};
    bool ready_{false};
};

#endif
