#pragma once

#include <stddef.h>
#include <stdint.h>

void arch_install_vectors(void);
void arch_sync_code_range(const void *base, size_t size);
void arch_exception_unhandled(void);
void arch_halt(void);
void arch_wait_for_interrupt(void);
