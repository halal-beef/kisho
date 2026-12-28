/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026 Shomy, R0rt1z2
 *
 * https://github.com/shomykohai/mtk-payloads/blob/main/common/include/mmio.h
 */

#pragma once

#include <stdint.h>

#define compiler_barrier() __asm__ volatile("" ::: "memory")
#define dmb(opt) __asm__ volatile("dmb " #opt ::: "memory")
#define dsb(opt) __asm__ volatile("dsb " #opt ::: "memory")
#define isb() __asm__ volatile("isb" ::: "memory")

#define mb() dsb(sy)
#define rmb() dsb(ld)
#define wmb() dsb(st)

#define smp_mb() dmb(ish)
#define smp_rmb() dmb(ishld)
#define smp_wmb() dmb(ishst)

#define __raw_readb(addr)                                               \
	({                                                              \
		uint8_t __v = (*(volatile uint8_t *)(uintptr_t)(addr)); \
		__v;                                                    \
	})

#define __raw_readw(addr)                                                 \
	({                                                                \
		uint16_t __v = (*(volatile uint16_t *)(uintptr_t)(addr)); \
		__v;                                                      \
	})

#define __raw_readl(addr)                                                 \
	({                                                                \
		uint32_t __v = (*(volatile uint32_t *)(uintptr_t)(addr)); \
		__v;                                                      \
	})

#define __raw_readq(addr)                                                 \
	({                                                                \
		uint64_t __v = (*(volatile uint64_t *)(uintptr_t)(addr)); \
		__v;                                                      \
	})

#define __raw_writeb(val, addr) \
	({ (*(volatile uint8_t *)(uintptr_t)(addr)) = (val); })

#define __raw_writew(val, addr) \
	({ (*(volatile uint16_t *)(uintptr_t)(addr)) = (val); })

#define __raw_writel(val, addr) \
	({ (*(volatile uint32_t *)(uintptr_t)(addr)) = (val); })

#define __raw_writeq(val, addr) \
	({ (*(volatile uint64_t *)(uintptr_t)(addr)) = (val); })

#define readb_relaxed(addr)                        \
	({                                         \
		uint8_t __v = __raw_readb(addr);   \
		compiler_barrier();                \
		__v;                               \
	})

#define readw_relaxed(addr)                        \
	({                                         \
		uint16_t __v = __raw_readw(addr);  \
		compiler_barrier();                \
		__v;                               \
	})

#define readl_relaxed(addr)                        \
	({                                         \
		uint32_t __v = __raw_readl(addr);  \
		compiler_barrier();                \
		__v;                               \
	})

#define readq_relaxed(addr)                        \
	({                                         \
		uint64_t __v = __raw_readq(addr);  \
		compiler_barrier();                \
		__v;                               \
	})

#define writeb_relaxed(val, addr)                  \
	({                                         \
		compiler_barrier();                \
		__raw_writeb(val, addr);           \
	})

#define writew_relaxed(val, addr)                  \
	({                                         \
		compiler_barrier();                \
		__raw_writew(val, addr);           \
	})

#define writel_relaxed(val, addr)                  \
	({                                         \
		compiler_barrier();                \
		__raw_writel(val, addr);           \
	})

#define writeq_relaxed(val, addr)                  \
	({                                         \
		compiler_barrier();                \
		__raw_writeq(val, addr);           \
	})

#define readb(addr)                              \
	({                                       \
		uint8_t __v = __raw_readb(addr); \
		rmb();                           \
		__v;                             \
	})

#define readw(addr)                               \
	({                                        \
		uint16_t __v = __raw_readw(addr); \
		rmb();                            \
		__v;                              \
	})

#define readl(addr)                               \
	({                                        \
		uint32_t __v = __raw_readl(addr); \
		rmb();                            \
		__v;                              \
	})

#define readq(addr)                               \
	({                                        \
		uint64_t __v = __raw_readq(addr); \
		rmb();                            \
		__v;                              \
	})

#define writeb(val, addr)                \
	({                               \
		wmb();                   \
		__raw_writeb(val, addr); \
	})

#define writew(val, addr)                \
	({                               \
		wmb();                   \
		__raw_writew(val, addr); \
	})

/* Complete peripheral writes before continuing the boot sequence. */
#define writel(val, addr)                \
	({                               \
		wmb();                   \
		__raw_writel(val, addr); \
		dsb(osh);                \
	})

#define writeq(val, addr)                \
	({                               \
		wmb();                   \
		__raw_writeq(val, addr); \
	})

#define setbits_8(addr, set) writeb_relaxed(readb_relaxed(addr) | (set), addr)

#define setbits_16(addr, set) writew_relaxed(readw_relaxed(addr) | (set), addr)

#define setbits_32(addr, set) writel(readl(addr) | (set), addr)

#define setbits_64(addr, set) writeq_relaxed(readq_relaxed(addr) | (set), addr)

#define clrbits_8(addr, clr) writeb_relaxed(readb_relaxed(addr) & ~(clr), addr)

#define clrbits_16(addr, clr) writew_relaxed(readw_relaxed(addr) & ~(clr), addr)

#define clrbits_32(addr, clr) writel(readl(addr) & ~(clr), addr)

#define clrbits_64(addr, clr) writeq_relaxed(readq_relaxed(addr) & ~(clr), addr)

#define clrsetbits_8(addr, clr, set) \
	writeb_relaxed((readb_relaxed(addr) & ~(clr)) | (set), addr)

#define clrsetbits_16(addr, clr, set) \
	writew_relaxed((readw_relaxed(addr) & ~(clr)) | (set), addr)

#define clrsetbits_32(addr, clr, set) \
	writel((readl(addr) & ~(clr)) | (set), addr)

#define clrsetbits_64(addr, clr, set) \
	writeq_relaxed((readq_relaxed(addr) & ~(clr)) | (set), addr)

#define setbits(addr, set) setbits_32(addr, set)
#define clrbits(addr, clr) clrbits_32(addr, clr)
#define clrsetbits(addr, clr, set) clrsetbits_32(addr, clr, set)
