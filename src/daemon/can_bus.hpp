#ifndef COMPANION_CAN_BUS_HPP
#define COMPANION_CAN_BUS_HPP

#include "unique_fd.hpp"
#include <cstddef>
#include <cstdint>

class CanBus {
  public:
    bool open(const char* iface);
    int fd() const {
        return fd_.get();
    }
    int read_payload(uint8_t* out, std::size_t out_len);

  private:
    UniqueFd fd_;
};

#endif
