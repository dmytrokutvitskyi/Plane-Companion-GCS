#include "i2c_bus.hpp"
#include "bus_codec.h"
#include <cstring>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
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

void I2cBus::close() {
    fd_.reset();
    linux_dev_ = false;
}

bool I2cBus::open(const char* path) {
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

bool I2cBus::open_sim(const char* path) {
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

bool I2cBus::open_linux(const char* path) {
    UniqueFd dev(::open(path, O_RDWR | O_CLOEXEC));
    if (!dev) {
        return false;
    }
    linux_dev_ = true;
    fd_ = static_cast<UniqueFd&&>(dev);
    return true;
}

bool I2cBus::write_read(uint8_t addr, const uint8_t* wr, std::size_t wr_len, uint8_t* rd,
                        std::size_t rd_len) {
    if (!fd_ || addr > 0x7Fu || wr_len > BUS_I2C_MAX || rd_len > BUS_I2C_MAX) {
        return false;
    }
    if (wr_len > 0u && wr == nullptr) {
        return false;
    }
    if (rd_len > 0u && rd == nullptr) {
        return false;
    }
    if (linux_dev_) {
        return write_read_linux(addr, wr, wr_len, rd, rd_len);
    }
    return write_read_sim(addr, wr, wr_len, rd, rd_len);
}

bool I2cBus::write_read_sim(uint8_t addr, const uint8_t* wr, std::size_t wr_len, uint8_t* rd,
                            std::size_t rd_len) {
    uint8_t req[BUS_I2C_MAX + 4];
    uint8_t rsp[BUS_I2C_MAX + 3];
    uint8_t status = 1;
    uint8_t got = 0;
    ssize_t nread = 0;
    int n = bus_i2c_pack_req(addr, wr, static_cast<uint8_t>(wr_len), static_cast<uint8_t>(rd_len),
                             req, sizeof(req));
    if (n < 0 || ::send(fd_.get(), req, static_cast<std::size_t>(n), 0) != n) {
        return false;
    }
    nread = ::recv(fd_.get(), rsp, sizeof(rsp), 0);
    if (nread < 3) {
        return false;
    }
    if (bus_i2c_unpack_rsp(rsp, static_cast<std::size_t>(nread), &status, rd, &got) != 0) {
        return false;
    }
    return status == 0u && got == rd_len;
}

bool I2cBus::write_read_linux(uint8_t addr, const uint8_t* wr, std::size_t wr_len, uint8_t* rd,
                              std::size_t rd_len) {
    i2c_msg msgs[2]{};
    i2c_rdwr_ioctl_data xfer{};
    int count = 0;
    if (wr_len > 0u) {
        msgs[count].addr = addr;
        msgs[count].flags = 0;
        msgs[count].len = static_cast<uint16_t>(wr_len);
        msgs[count].buf = const_cast<uint8_t*>(wr);
        count += 1;
    }
    if (rd_len > 0u) {
        msgs[count].addr = addr;
        msgs[count].flags = I2C_M_RD;
        msgs[count].len = static_cast<uint16_t>(rd_len);
        msgs[count].buf = rd;
        count += 1;
    }
    if (count == 0) {
        return false;
    }
    xfer.msgs = msgs;
    xfer.nmsgs = static_cast<uint32_t>(count);
    return ::ioctl(fd_.get(), I2C_RDWR, &xfer) >= 0;
}
