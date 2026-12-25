#include "spi_imu.h"
#include <stddef.h>

static uint8_t g_regs[128];
static uint8_t g_ptr;
static int g_read;

void spi_imu_init(void) {
    uint32_t i = 0;
    for (i = 0; i < sizeof(g_regs); ++i) {
        g_regs[i] = 0;
    }
    g_regs[0x4F] = 0x06;
    g_regs[0x50] = 0x06;
    g_regs[0x75] = 0x47;
    for (i = 0x1D; i <= 0x29; i += 2u) {
        g_regs[i] = 0x80;
    }
    g_ptr = 0;
    g_read = 0;
}

void spi_imu_set_sample(int16_t ax, int16_t ay, int16_t az, int16_t gz) {
    if ((g_regs[0x4E] & 0x0Fu) != 0x0Fu) {
        return;
    }
    g_regs[0x1D] = 0;
    g_regs[0x1E] = 0;
    g_regs[0x1F] = (uint8_t)((uint16_t)ax >> 8);
    g_regs[0x20] = (uint8_t)((uint16_t)ax & 0xFFu);
    g_regs[0x21] = (uint8_t)((uint16_t)ay >> 8);
    g_regs[0x22] = (uint8_t)((uint16_t)ay & 0xFFu);
    g_regs[0x23] = (uint8_t)((uint16_t)az >> 8);
    g_regs[0x24] = (uint8_t)((uint16_t)az & 0xFFu);
    g_regs[0x29] = (uint8_t)((uint16_t)gz >> 8);
    g_regs[0x2A] = (uint8_t)((uint16_t)gz & 0xFFu);
}

uint8_t spi_imu_transfer(uint8_t mosi) {
    uint8_t miso = 0;
    if (g_read != 0) {
        miso = g_regs[g_ptr & 0x7Fu];
        g_ptr = (uint8_t)(g_ptr + 1u);
        return miso;
    }
    g_read = (mosi & 0x80u) != 0u;
    g_ptr = (uint8_t)(mosi & 0x7Fu);
    if (g_read == 0) {
        g_read = -1;
    }
    return 0;
}

void spi_imu_write_data(uint8_t value) {
    if (g_read < 0) {
        g_regs[g_ptr & 0x7Fu] = value;
        g_read = 0;
    }
}

void spi_imu_cs(int selected) {
    if (selected == 0) {
        g_read = 0;
    }
}

int spi_imu_read_whoami(void) {
    uint8_t value = 0;
    spi_imu_cs(1);
    (void)spi_imu_transfer(0xF5);
    value = spi_imu_transfer(0x00);
    spi_imu_cs(0);
    return value;
}
