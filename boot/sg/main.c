#include <drivers/acpm/acpm_mailbox_regs.h>
#include <drivers/clock/clock.h>
#include <arch/mmio.h>

volatile uint8_t g_sg_clock_variant;

void sg_main(void)
{
	writel(0xabcd1234, ACPM_AP_ISSR3);
	writel(0x80000, ACPM_INTGR0);
	while (readl(ACPM_AP_ISSR3) != 0)
		;
	clock_init_sleepgo();
}
