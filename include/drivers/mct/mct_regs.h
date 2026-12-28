#pragma once

#define MCT_BASE    0x10040000

#define MCT_G_CNT_L (MCT_BASE + 0x100)
#define MCT_G_CNT_U (MCT_BASE + 0x104)
#define MCT_G_TCON  (MCT_BASE + 0x240)
#define MCT_START   (1 << 8)
