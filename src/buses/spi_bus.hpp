#ifndef COMPANION_SPI_BUS_HPP
#define COMPANION_SPI_BUS_HPP

#include "unique_fd.hpp"
#include <cstddef>
#include <cstdint>

class SpiBus {
  public:
    bool open(const char* path);
    void close();
    bool transfer(const uint8_t* tx, uint8_t* rx, std::size_t len);
    bool ready() const {
        return fd_.get() >= 0;
    }

  private:
    bool open_sim(const char* path);
    bool open_linux(const char* path);
    bool transfer_sim(const uint8_t* tx, uint8_t* rx, std::size_t len);
    bool transfer_linux(const uint8_t* tx, uint8_t* rx, std::size_t len);

    UniqueFd fd_;
    bool linux_dev_{false};
};

#endif
