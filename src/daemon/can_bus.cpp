#include "can_bus.hpp"
#include "runtime.hpp"
#include <cstring>
#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

bool CanBus::open(const char* iface) {
    UniqueFd sock(socket(PF_CAN, SOCK_RAW, CAN_RAW));
    int enable = 1;
    ifreq ifr{};
    sockaddr_can addr{};

    if (!sock || iface == nullptr) {
        return false;
    }
    if (setsockopt(sock.get(), SOL_CAN_RAW, CAN_RAW_FD_FRAMES, &enable, sizeof(enable)) < 0) {
        return false;
    }
    copy_cstr(ifr.ifr_name, sizeof(ifr.ifr_name), iface);
    if (ioctl(sock.get(), SIOCGIFINDEX, &ifr) < 0) {
        return false;
    }
    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;
    if (bind(sock.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        return false;
    }
    if (set_nonblock(sock.get()) < 0) {
        return false;
    }
    fd_ = static_cast<UniqueFd&&>(sock);
    return true;
}

int CanBus::read_payload(uint8_t* out, std::size_t out_len) {
    canfd_frame frame{};
    ssize_t n = 0;

    if (!fd_ || out == nullptr) {
        return -1;
    }
    n = read(fd_.get(), &frame, sizeof(frame));
    if (n < 0) {
        return -1;
    }
    if (n == CANFD_MTU && static_cast<std::size_t>(frame.len) >= out_len) {
        std::memcpy(out, frame.data, out_len);
        return static_cast<int>(out_len);
    }
    return 1;
}
