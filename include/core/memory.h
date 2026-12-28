#pragma once

#include <stddef.h>
#include <stdint.h>

void *memcpy(void *destination, const void *source, size_t size);
void *memset(void *destination, int value, size_t size);
int memcmp(const void *left, const void *right, size_t size);

/* Buffer fields may be unaligned. */
static inline uint32_t read_le32(const uint8_t *address)
{
	return (uint32_t)address[0] | ((uint32_t)address[1] << 8) |
	       ((uint32_t)address[2] << 16) | ((uint32_t)address[3] << 24);
}

static inline uint64_t read_le64(const uint8_t *address)
{
	return (uint64_t)read_le32(address) |
	       ((uint64_t)read_le32(address + 4) << 32);
}

/* Alignment must be a nonzero power of two. */
static inline uint64_t align_up(uint64_t value, uint64_t alignment)
{
	return (value + alignment - 1) & ~(alignment - 1);
}
