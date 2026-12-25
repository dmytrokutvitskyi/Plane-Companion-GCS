#include "spi_bus.hpp"
#include "bus_codec.h"
#include <cstring>
#include <fcntl.h>
#include <linux/spi/spidev.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

namespace {

const char* sim_path(const char* path) {
    if (path == nullptr) {
        return nullptr;
    }
    if (std::strncmp(path, "sim:", 4) == 0) {
        return path + 4;
    }
    return nullptr;
}

} // namespace

void SpiBus::close() {
    fd_.reset();
    linux_dev_ = false;
}

bool SpiBus::open(const char* path) {
    const char* sock = sim_path(path);
    fd_.reset();
    linux_dev_ = false;
    if (path == nullptr || path[0] == '\0') {
        return false;
    }
    if (sock != nullptr) {
        return open_sim(sock);
    }
    return open_linux(path);
}

bool SpiBus::open_sim(const char* path) {
    sockaddr_un addr{};
    UniqueFd sock(::socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0));
    if (!sock || path == nullptr || std::strlen(path) >= sizeof(addr.sun_path)) {
        return false;
    }
    addr.sun_family = AF_UNIX;
    std::memcpy(addr.sun_path, path, std::strlen(path) + 1u);
    if (::connect(sock.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        return false;
    }
    timeval tv{};
    tv.tv_usec = 50000;
    if (::setsockopt(sock.get(), SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0 ||
        ::setsockopt(sock.get(), SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) < 0) {
        return false;
    }
    fd_ = static_cast<UniqueFd&&>(sock);
    return true;
}

bool SpiBus::open_linux(const char* path) {
    uint8_t mode = SPI_MODE_0;
    uint8_t bits = 8;
    uint32_t speed = 1000000;
    UniqueFd dev(::open(path, O_RDWR | O_CLOEXEC));
    if (!dev) {
        return false;
    }
    if (::ioctl(dev.get(), SPI_IOC_WR_MODE, &mode) < 0 ||
        ::ioctl(dev.get(), SPI_IOC_WR_BITS_PER_WORD, &bits) < 0 ||
        ::ioctl(dev.get(), SPI_IOC_WR_MAX_SPEED_HZ, &speed) < 0) {
        return false;
    }
    linux_dev_ = true;
    fd_ = static_cast<UniqueFd&&>(dev);
    return true;
}

bool SpiBus::transfer(const uint8_t* tx, uint8_t* rx, std::size_t len) {
    if (!fd_ || tx == nullptr || rx == nullptr || len == 0u || len > BUS_SPI_MAX) {
        return false;
    }
    if (linux_dev_) {
        return transfer_linux(tx, rx, len);
    }
    return transfer_sim(tx, rx, len);
}

bool SpiBus::transfer_sim(const uint8_t* tx, uint8_t* rx, std::size_t len) {
    uint8_t req[BUS_SPI_MAX + 3];
    uint8_t rsp[BUS_SPI_MAX + 3];
    uint16_t got = 0;
    ssize_t nread = 0;
    int n = bus_spi_pack_req(tx, static_cast<uint16_t>(len), req, sizeof(req));
    if (n < 0 || ::send(fd_.get(), req, static_cast<std::size_t>(n), 0) != n) {
        return false;
    }
    nread = ::recv(fd_.get(), rsp, sizeof(rsp), 0);
    if (nread < 3 || bus_spi_unpack_rsp(rsp, static_cast<std::size_t>(nread), rx, &got) != 0) {
        return false;
    }
    return got == len;
}

bool SpiBus::transfer_linux(const uint8_t* tx, uint8_t* rx, std::size_t len) {
    spi_ioc_transfer xfer{};
    xfer.tx_buf = reinterpret_cast<uintptr_t>(tx);
    xfer.rx_buf = reinterpret_cast<uintptr_t>(rx);
    xfer.len = static_cast<uint32_t>(len);
    xfer.speed_hz = 1000000;
    xfer.bits_per_word = 8;
    return ::ioctl(fd_.get(), SPI_IOC_MESSAGE(1), &xfer) >= 0;
}
