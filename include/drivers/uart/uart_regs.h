#pragma once

#define UART_BASE           0x10540000

#define UART_ULCON          0x0000
#define UART_UCON           0x0004
#define UART_UFCON          0x0008
#define UART_UMCON          0x000c
#define UART_UTRSTAT        0x0010
#define UART_UTXH           0x0020
#define UART_UBRDIV         0x0028
#define UART_UFRACVAL       0x002c
#define UART_UINTM          0x0038
#define UART_USI_CON        0x00c4

#define USI_CON_RESET       (1 << 0)
#define ULCON_CS8           3
#define UCON_RXMODE_CPU     (1 << 0)
#define UCON_TXMODE_CPU     (1 << 2)
#define UCON_TIMEOUT(value) ((value) << 12)
#define UFCON_FIFOMODE      (1 << 0)
#define UTRSTAT_TXFE        (1 << 1)
#define UTRSTAT_TXE         (1 << 2)
#define UINTM_MASK_ALL      0x0f

#define UBRDIV_MASK         0xffff
#define UFRACVAL_MASK       0xffff
#define UART_OVERSAMPLING   16
