#ifndef PERIPHERALS_H
#define PERIPHERALS_H
#include <stdint.h>
#include <stdbool.h>

uint32_t timer_us(void);
void clock_init(void);
void delay_us(uint32_t us);
void delay_ms(uint32_t ms);
void uart_init(void);
void uart_send_string(const char *s);
#endif
