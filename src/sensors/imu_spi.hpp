#ifndef COMPANION_IMU_SPI_HPP
#define COMPANION_IMU_SPI_HPP

#include "icm42688.h"
#include "spi_bus.hpp"
#include <cstddef>
#include <cstdint>

class ImuSpi {
  public:
    bool open(const char* path);
    void close();
    bool read(icm42688_sample_t* sample);
    uint8_t whoami() const {
        return whoami_;
    }
    bool ready() const {
        return ready_;
    }

  private:
    bool read_reg(uint8_t reg, uint8_t* data, std::size_t len);
    bool write_reg(uint8_t reg, uint8_t value);

    SpiBus bus_;
    uint8_t whoami_{0};
    bool ready_{false};
};

#endif
