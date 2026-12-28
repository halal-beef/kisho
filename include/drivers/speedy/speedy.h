#pragma once

#include <stddef.h>
#include <stdint.h>

int speedy_init(uintptr_t base);
int speedy_read(uintptr_t base, uint32_t slave, uint8_t register_address, uint8_t *value_out);
int speedy_write(uintptr_t base, uint32_t slave, uint8_t register_address, uint8_t value);
