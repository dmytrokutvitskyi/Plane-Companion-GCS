#ifndef COMPANION_I2C_BUS_HPP
#define COMPANION_I2C_BUS_HPP

#include "unique_fd.hpp"
#include <cstddef>
#include <cstdint>

class I2cBus {
  public:
    bool open(const char* path);
    void close();
    bool write_read(uint8_t addr, const uint8_t* wr, std::size_t wr_len, uint8_t* rd,
                    std::size_t rd_len);
    bool ready() const {
        return fd_.get() >= 0;
    }

  private:
    bool open_sim(const char* path);
    bool open_linux(const char* path);
    bool write_read_sim(uint8_t addr, const uint8_t* wr, std::size_t wr_len, uint8_t* rd,
                        std::size_t rd_len);
    bool write_read_linux(uint8_t addr, const uint8_t* wr, std::size_t wr_len, uint8_t* rd,
                          std::size_t rd_len);

    UniqueFd fd_;
    bool linux_dev_{false};
};

#endif
