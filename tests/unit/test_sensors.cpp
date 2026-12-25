#include "bmp390.h"
#include "boot_slot.hpp"
#include "bus_codec.h"
#include "icm42688.h"
#include <cstdint>
#include <gtest/gtest.h>

TEST(BusCodec, SpiRoundTrip) {
    const uint8_t tx[] = {0xF5, 0x00};
    uint8_t packed[8];
    uint8_t out[4];
    uint16_t len = 0;
    int n = bus_spi_pack_req(tx, 2, packed, sizeof(packed));
    ASSERT_EQ(n, 5);
    ASSERT_EQ(bus_spi_unpack_req(packed, static_cast<size_t>(n), out, &len), 0);
    EXPECT_EQ(len, 2);
    EXPECT_EQ(out[0], 0xF5);
}

TEST(BusCodec, I2cNack) {
    uint8_t packed[8];
    uint8_t status = 0;
    uint8_t rd[2];
    uint8_t rd_len = 0;
    int n = bus_i2c_pack_rsp(1, nullptr, 0, packed, sizeof(packed));
    ASSERT_EQ(n, 3);
    ASSERT_EQ(bus_i2c_unpack_rsp(packed, static_cast<size_t>(n), &status, rd, &rd_len), 0);
    EXPECT_EQ(status, 1);
    EXPECT_EQ(rd_len, 0);
}

TEST(Icm42688, DecodeLevelSample) {
    uint8_t raw[14]{};
    icm42688_sample_t sample{};
    raw[6] = 0x08;
    raw[7] = 0x00;
    ASSERT_EQ(icm42688_decode_sample(raw, &sample), 0);
    EXPECT_NEAR(sample.accel_z_g, 1.0f, 0.01f);
}

TEST(Bmp390, CompensatesLinearModel) {
    uint8_t nvm[BMP390_NVM_LEN]{};
    uint8_t raw[6]{};
    bmp390_calib_t calib{};
    bmp390_sample_t sample{};
    nvm[0] = 0x70;
    nvm[1] = 0x6B;
    nvm[2] = 0xBC;
    nvm[3] = 0x4E;
    nvm[5] = 0xF6;
    nvm[6] = 0x68;
    nvm[7] = 0x00;
    nvm[8] = 0x40;
    nvm[11] = 0xD4;
    nvm[12] = 0x30;
    raw[0] = 0x00;
    raw[1] = 0x20;
    raw[2] = 0x0C;
    raw[3] = 0x4D;
    raw[4] = 0xC2;
    raw[5] = 0x7F;
    ASSERT_EQ(bmp390_parse_nvm(nvm, &calib), 0);
    ASSERT_EQ(bmp390_compensate(raw, &calib, &sample), 0);
    EXPECT_NEAR(sample.pressure_pa, 107946.0f, 20.0f);
    EXPECT_NEAR(sample.temperature_c, 25.0f, 1.5f);
}

TEST(BootSlot, ReadsCmdline) {
    EXPECT_STREQ(boot_slot_resolve(nullptr, "console=ttyAMA0 companion.slot=B quiet"), "B");
    EXPECT_STREQ(boot_slot_resolve("A", "companion.slot=B"), "A");
    EXPECT_STREQ(boot_slot_resolve(nullptr, "console=ttyAMA0"), "A");
}
