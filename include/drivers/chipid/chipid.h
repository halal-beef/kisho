#pragma once

#include <stdint.h>
#include <arch/mmio.h>
#include <drivers/chipid/chipid_regs.h>

uint32_t chipid_latch_evt1(void);
uint32_t chipid_is_evt1(void);

static inline uint32_t chipid_main_rev(void)
{
	return (readl(CHIPID_REVISION) >> CHIPID_MAIN_REV_SHIFT) &
	       CHIPID_REV_MASK;
}

static inline uint32_t chipid_sub_rev(void)
{
	return (readl(CHIPID_REVISION) >> CHIPID_SUB_REV_SHIFT) &
	       CHIPID_REV_MASK;
}

static inline uint32_t chipid_product_id(void)
{
	return readl(CHIPID_PRODUCT_ID);
}

static inline uint32_t chipid_unique_low(void)
{
	return readl(CHIPID_UNIQUE_LOW);
}

static inline uint32_t chipid_unique_high(void)
{
	return readl(CHIPID_UNIQUE_HIGH);
}

static inline uint32_t chipid_fuse_b_high(void)
{
	return readl(CHIPID_FUSE_B_HIGH);
}

static inline uint32_t chipid_fuse_40(void)
{
	return readl(CHIPID_FUSE_40);
}

/* Stock samples the high word first for each 48-bit value. */
static inline uint64_t chipid_fuse_a(void)
{
	uint64_t high = readl(CHIPID_FUSE_A_HIGH) & 0xffff;

	return (high << 32) | readl(CHIPID_FUSE_A_LOW);
}

static inline uint64_t chipid_fuse_b(void)
{
	uint64_t high = chipid_fuse_b_high() & 0xffff;

	return (high << 32) | readl(CHIPID_FUSE_B_LOW);
}
