#ifndef COMPANION_MCU_BOARD_H
#define COMPANION_MCU_BOARD_H

#include <stdint.h>

#define UART0_BASE 0x40004000u
#define TIMER0_BASE 0x40000000u
#define FPGAIO_BASE 0x40028000u
#define TIMER0_IRQ 8u
#define SYSCLK_HZ 25000000u

void board_init(void);
void uart_write(const uint8_t* data, uint32_t len);
void led_set(uint32_t mask);
void timer0_start_50hz(void);

#endif
