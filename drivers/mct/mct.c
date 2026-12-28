#include <drivers/mct/mct.h>
#include <drivers/mct/mct_regs.h>
#include <arch/mmio.h>

uint64_t mct_read(void)
{
	uint32_t first = readl(MCT_G_CNT_U);
	uint32_t low = readl(MCT_G_CNT_L);
	uint32_t high = readl(MCT_G_CNT_U);

	if (first != high)
		low = readl(MCT_G_CNT_L);
	return ((uint64_t)high << 32) | low;
}

void mct_start(void)
{
	setbits_32(MCT_G_TCON, MCT_START);
}

void mct_init(void)
{
	if (mct_read() != 0) {
		writel(0, MCT_G_CNT_U);
		writel(0, MCT_G_CNT_L);
	}
	mct_start();
}

void mct_ensure_running(void)
{
	if ((readl(MCT_G_TCON) & MCT_START) == 0)
		mct_init();
}

int mct_prepare_delay(void)
{
	uint64_t start;

	if (!(readl(MCT_G_TCON) & MCT_START))
		mct_start();

	start = mct_read();
	for (unsigned int i = 0; i < 1024; i++) {
		if (mct_read() != start && (readl(MCT_G_TCON) & MCT_START))
			return 0;
	}
	return -1;
}

void mct_udelay(uint64_t usec)
{
	uint64_t deadline;

	mct_ensure_running();
	deadline = mct_read() + (usec * MCT_FREQUENCY_HZ) / ((uint64_t)1000000);
	while (mct_read() < deadline)
		;
}
