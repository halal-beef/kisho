#pragma once

#include <stddef.h>
#include <stdint.h>

void uart_init(uint32_t input_clock_hz, uint32_t baud_rate);
void uart_putc(char value);
void uart_puts(const char *text);
