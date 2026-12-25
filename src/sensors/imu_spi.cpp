#include "imu_spi.hpp"
#include <chrono>
#include <thread>

void ImuSpi::close() {
    bus_.close();
    ready_ = false;
    whoami_ = 0;
}

bool ImuSpi::open(const char* path) {
    uint8_t who = 0;
    ready_ = false;
    whoami_ = 0;
    if (!bus_.open(path) || !read_reg(ICM42688_WHOAMI_REG, &who, 1u)) {
        return false;
    }
    whoami_ = who;
    if (who != ICM42688_WHOAMI_VALUE || !write_reg(ICM42688_PWR_MGMT0, ICM42688_PWR_LN)) {
        return false;
    }
    std::this_thread::sleep_for(std::chrono::microseconds(200));
    std::this_thread::sleep_for(std::chrono::milliseconds(45));
    uint8_t pwr = 0;
    if (!read_reg(ICM42688_PWR_MGMT0, &pwr, 1u) || (pwr & 0x0Fu) != ICM42688_PWR_LN) {
        return false;
    }
    ready_ = true;
    return true;
}

bool ImuSpi::read(icm42688_sample_t* sample) {
    uint8_t raw[14];
    if (!ready_ || sample == nullptr || !read_reg(ICM42688_TEMP_DATA1, raw, sizeof(raw))) {
        return false;
    }
    for (std::size_t i = 0; i < sizeof(raw); i += 2u) {
        if (icm42688_be16(raw + i) == static_cast<int16_t>(0x8000)) {
            return false;
        }
    }
    return icm42688_decode_sample(raw, sample) == 0;
}

bool ImuSpi::read_reg(uint8_t reg, uint8_t* data, std::size_t len) {
    uint8_t tx[16]{};
    uint8_t rx[16]{};
    if (data == nullptr || len == 0u || len > 14u) {
        return false;
    }
    tx[0] = static_cast<uint8_t>(reg | ICM42688_SPI_READ);
    if (!bus_.transfer(tx, rx, len + 1u)) {
        return false;
    }
    for (std::size_t i = 0; i < len; ++i) {
        data[i] = rx[i + 1u];
    }
    return true;
}

bool ImuSpi::write_reg(uint8_t reg, uint8_t value) {
    uint8_t tx[2] = {static_cast<uint8_t>(reg & 0x7Fu), value};
    uint8_t rx[2]{};
    return bus_.transfer(tx, rx, 2u);
}
