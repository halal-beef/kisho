#pragma once

#include <stdint.h>

#define GPIO_ALIVE_BASE        0x15850000
#define GPIO_PERIC0_BASE       0x10430000

#define GPA2_BASE              (GPIO_ALIVE_BASE + 0x40)
#define GPP4_BASE              (GPIO_PERIC0_BASE + 0x80)
#define GPA2_PUD               (GPA2_BASE + 0x08)
#define GPP4_CON               (GPP4_BASE + 0x00)

#define GPIO_FIELD(pin, value) ((uint32_t)(value) << (4 * (pin)))
#define GPIO_FIELD_MASK(pin)   GPIO_FIELD(pin, 0xf)
#define GPP4_FUNC_UART_DBG     3
