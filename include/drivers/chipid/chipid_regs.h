#pragma once

#define CHIPID_BASE           0x10000000

#define CHIPID_PRODUCT_ID     (CHIPID_BASE + 0x00)
#define CHIPID_UNIQUE_LOW     (CHIPID_BASE + 0x04)
#define CHIPID_UNIQUE_HIGH    (CHIPID_BASE + 0x08)
#define CHIPID_REVISION       (CHIPID_BASE + 0x10)
#define CHIPID_MAIN_REV_SHIFT 20
#define CHIPID_SUB_REV_SHIFT  16
#define CHIPID_REV_MASK       0xf

/* Two 48-bit fuse samples used for CPU PLL voltage adjustments. */
#define CHIPID_FUSE_A_LOW     (CHIPID_BASE + 0x18)
#define CHIPID_FUSE_A_HIGH    (CHIPID_BASE + 0x1c)
#define CHIPID_FUSE_B_LOW     (CHIPID_BASE + 0x34)
#define CHIPID_FUSE_B_HIGH    (CHIPID_BASE + 0x38)
#define CHIPID_FUSE_40        (CHIPID_BASE + 0x40)
