#ifndef COMPANION_UART_BUS_HPP
#define COMPANION_UART_BUS_HPP

#include "unique_fd.hpp"
#include <cstddef>
#include <cstdint>

class UartBus {
  public:
    bool open(const char* path);
    int fd() const {
        return fd_.get();
    }
    int read_into(uint8_t* buf, std::size_t len);

  private:
    UniqueFd fd_;
};

#endif
