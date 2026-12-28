#pragma once

#include <stddef.h>
#include <stdint.h>

#define MCT_FREQUENCY_HZ ((uint64_t)26000000)

/* Resume preserves the counter. Cold initialization resets it. */
void mct_start(void);
void mct_init(void);
void mct_ensure_running(void);
uint64_t mct_read(void);
int mct_prepare_delay(void);
void mct_udelay(uint64_t usec);
