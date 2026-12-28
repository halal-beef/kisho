#include <arch/mmio.h>
#include <drivers/pmu/pmu.h>
#include <drivers/pmu/pmu_regs.h>

uint32_t pmu_reset_status(void)
{
	return readl(PMU_RESET_STATUS);
}

uint32_t pmu_inform1(void)
{
	return readl(PMU_INFORM1);
}

int pmu_is_warm_resume(void)
{
	return pmu_inform1() == INFORM1_WARM_MARKER;
}

void pmu_clear_stale_inform1(void)
{
	/* Three separate samples and conditional writes, in entry-call order. */
	if ((pmu_reset_status() & RESET_WARM) != 0)
		writel(0, PMU_INFORM1);
	if ((pmu_reset_status() & RESET_LITTLE_WDT) != 0)
		writel(0, PMU_INFORM1);
	if ((pmu_reset_status() & RESET_APM_WDT) != 0)
		writel(0, PMU_INFORM1);
}

void pmu_prepare_coldboot(void)
{
	writel(0x7300, PMU_PS_HOLD);
}

void pmu_clear_drex_calibration7_low_nibble(void)
{
	clrbits_32(PMU_DREX_CALIBRATION7, 0xf);
}

void pmu_xclkout0_init(void)
{
	uint32_t value = readl(PMU_DEBUG);

	value = (value & ~(0x3f << 8)) | (1 << 8);
	writel(value & ~(1 << 0), PMU_DEBUG);
}

void pmu_set_xwrstbi(void)
{
	setbits_32(PMU_SYSTEM_OUT, 1 << 8);
}

void pmu_release_apm(void)
{
	setbits_32(PMU_APM_OUT, 0x40);
}

void pmu_release_dnc_cpu1(void)
{
	setbits_32(PMU_DNC_CPU1_OUT, 1);
}

void pmu_clear_sysip_dat3(void)
{
	writel(0, PMU_SYSIP_DAT3);
}

void pmu_set_sysip_dat3(uint32_t mask)
{
	setbits_32(PMU_SYSIP_DAT3, mask);
}

int pmu_dram_reset(int reset)
{
	uint32_t value = readl(PMU_MIF_OUT);

	if (reset == 0)
		value &= ~(1 << 22);
	else
		value |= 1 << 22;

	writel(value, PMU_MIF_OUT);
	return 0;
}
