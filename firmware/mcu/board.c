#include "board.h"

#define REG32(addr) (*(volatile uint32_t*)(addr))

#define UART_DATA REG32(UART0_BASE + 0x00u)
#define UART_STATE REG32(UART0_BASE + 0x04u)
#define UART_CTRL REG32(UART0_BASE + 0x08u)
#define UART_BAUDDIV REG32(UART0_BASE + 0x10u)
#define TIMER_CTRL REG32(TIMER0_BASE + 0x00u)
#define TIMER_VALUE REG32(TIMER0_BASE + 0x04u)
#define TIMER_RELOAD REG32(TIMER0_BASE + 0x08u)
#define TIMER_INT REG32(TIMER0_BASE + 0x0Cu)
#define FPGAIO_LED REG32(FPGAIO_BASE + 0x00u)
#define NVIC_ISER0 REG32(0xE000E100u)
#define NVIC_IPR_TIMER0 (*(volatile uint8_t*)(0xE000E400u + TIMER0_IRQ))

void board_init(void) {
    UART_BAUDDIV = 16u;
    UART_CTRL = 1u;
    FPGAIO_LED = 0u;
}

void uart_write(const uint8_t* data, uint32_t len) {
    uint32_t i = 0;
    if (data == 0) {
        return;
    }
    for (i = 0; i < len; ++i) {
        while ((UART_STATE & 1u) != 0u) {
        }
        UART_DATA = data[i];
    }
}

void led_set(uint32_t mask) {
    FPGAIO_LED = mask & 0x3u;
}

void timer0_start_50hz(void) {
    TIMER_CTRL = 0u;
    TIMER_RELOAD = SYSCLK_HZ / 50u;
    TIMER_VALUE = TIMER_RELOAD;
    TIMER_INT = 1u;
    NVIC_IPR_TIMER0 = 0xC0u;
    NVIC_ISER0 = (1u << TIMER0_IRQ);
    TIMER_CTRL = 0x9u;
}
