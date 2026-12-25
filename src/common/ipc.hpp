#ifndef COMPANION_IPC_HPP
#define COMPANION_IPC_HPP

#include <cstdint>

inline constexpr uint16_t kIpcMagic = 0xC0DA;
inline constexpr int kIpcHealthTimeoutMs = 5000;

enum class IpcType : uint16_t {
    HealthReq = 1,
    HealthAck = 2,
    GetStatus = 3,
    Status = 4,
    EnterOta = 5,
    LeaveOta = 6,
};

struct IpcMsg {
    uint16_t magic;
    uint16_t type;
    uint32_t seq;
    char state[16];
    uint32_t crc_errors;
    uint32_t dropped_frames;
    uint32_t uptime_s;
    char slot[4];
    float hz;
};

#endif
