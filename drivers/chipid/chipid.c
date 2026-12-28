#include <drivers/chipid/chipid.h>

static uint32_t evt1_latched;
static uint32_t evt1_valid;

uint32_t chipid_latch_evt1(void)
{
#ifdef SG_BUILD
	/* SleepGo restores the retained clock variant without reading CHIPID. */
	extern volatile uint8_t g_sg_clock_variant;

	evt1_latched = g_sg_clock_variant;
#else
	evt1_latched = chipid_main_rev() != 0;
#endif
	evt1_valid = 1;
	return evt1_latched;
}

uint32_t chipid_is_evt1(void)
{
	return evt1_valid ? evt1_latched : chipid_latch_evt1();
}
