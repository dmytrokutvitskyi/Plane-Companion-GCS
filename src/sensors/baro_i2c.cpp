#include "baro_i2c.hpp"
#include <chrono>
#include <thread>

void BaroI2c::close() {
    bus_.close();
    ready_ = false;
}

bool BaroI2c::open(const char* path) {
    uint8_t chip = 0;
    uint8_t nvm[BMP390_NVM_LEN];
    ready_ = false;
    if (!bus_.open(path) || !read_reg(BMP390_CHIP_ID_REG, &chip, 1u) ||
        chip != BMP390_CHIP_ID_VALUE) {
        return false;
    }
    if (!read_reg(BMP390_NVM_START, nvm, BMP390_NVM_LEN) || bmp390_parse_nvm(nvm, &calib_) != 0) {
        return false;
    }
    if (!write_reg(BMP390_PWR_CTRL, BMP390_PWR_NORMAL)) {
        return false;
    }
    for (int attempt = 0; attempt < 50; ++attempt) {
        uint8_t status = 0;
        if (!read_reg(BMP390_STATUS_REG, &status, 1u)) {
            return false;
        }
        if ((status & BMP390_DRDY_MASK) == BMP390_DRDY_MASK) {
            ready_ = true;
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}

bool BaroI2c::read(bmp390_sample_t* sample) {
    uint8_t status = 0;
    uint8_t raw[6];
    if (!ready_ || sample == nullptr || !read_reg(BMP390_STATUS_REG, &status, 1u) ||
        (status & BMP390_DRDY_MASK) != BMP390_DRDY_MASK ||
        !read_reg(BMP390_DATA_REG, raw, sizeof(raw))) {
        return false;
    }
    return bmp390_compensate(raw, &calib_, sample) == 0;
}

bool BaroI2c::read_reg(uint8_t reg, uint8_t* data, std::size_t len) {
    return bus_.write_read(BMP390_I2C_ADDR, &reg, 1u, data, len);
}

bool BaroI2c::write_reg(uint8_t reg, uint8_t value) {
    uint8_t wr[2] = {reg, value};
    return bus_.write_read(BMP390_I2C_ADDR, wr, 2u, nullptr, 0u);
}
