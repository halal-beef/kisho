#pragma once

#include <stdint.h>

#define SPEEDY0_BASE               0x15940000
#define SPEEDY1_BASE               0x15950000

#define SPEEDY_CTRL_OFFSET         0x000
#define SPEEDY_FIFO_CTRL_OFFSET    0x004
#define SPEEDY_COMMAND_OFFSET      0x008
#define SPEEDY_INT_ENABLE_OFFSET   0x00c
#define SPEEDY_INT_STATUS_OFFSET   0x010
#define SPEEDY_FIFO_STATUS_OFFSET  0x030
#define SPEEDY_TX_DATA_OFFSET      0x034
#define SPEEDY_RX_DATA_OFFSET      0x038

#define SPEEDY_CTRL_ENABLE         (1 << 0)
#define SPEEDY_CTRL_SW_RESET       (1 << 31)
#define SPEEDY_FIFO_RESET          (1 << 31)
#define SPEEDY_FIFO_EMPTY          (1 << 6)
#define SPEEDY_TRANSFER_DONE       (1 << 0)
#define SPEEDY_INT_READ_MASK       0x4007030e
#define SPEEDY_INT_WRITE_MASK      0x4030001f

#define SPEEDY_FIFO_SINGLE_TRIGGER 0x101
#define SPEEDY_ACCESS_RANDOM       (1 << 19)
#define SPEEDY_DIRECTION_WRITE     (1 << 20)
#define SPEEDY_ADDRESS_SHIFT       7
