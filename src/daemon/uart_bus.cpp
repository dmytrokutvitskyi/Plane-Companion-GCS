#include "uart_bus.hpp"
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

bool UartBus::open(const char* path) {
    if (path == nullptr) {
        return false;
    }
    fd_.reset(::open(path, O_RDONLY | O_NOCTTY | O_NONBLOCK));
    if (fd_) {
        ::tcflush(fd_.get(), TCIFLUSH);
    }
    return static_cast<bool>(fd_);
}

int UartBus::read_into(uint8_t* buf, std::size_t len) {
    if (!fd_ || buf == nullptr) {
        return -1;
    }
    return static_cast<int>(::read(fd_.get(), buf, len));
}
