#include <boot/early.h>
#include <drivers/gpio/gpio.h>
#include <drivers/pmic/pmic.h>
#include <drivers/pmu/pmu.h>

early_result_t boot_prepare_early_platform(void)
{
	early_result_t result;

	result.stage = STAGE_RESET;
	pmu_clear_stale_inform1();
	if (pmu_is_warm_resume()) {
		result.stage = STAGE_WARM_CMU;
		result.status = EARLY_WARM_READY;
		return result;
	}

	result.stage = STAGE_COLD_POWER;
	pmu_prepare_coldboot();
	gpio_configure_power_key();
	pmu_clear_drex_calibration7_low_nibble();
	pmu_xclkout0_init();
	pmu_set_xwrstbi();

	result.stage = STAGE_PMIC;
	if (pmic_early_init() != 0) {
		result.status = EARLY_PMIC_FAILURE;
		return result;
	}
	result.stage = STAGE_ECT_SELECT;
	result.status = EARLY_COLD_READY;
	return result;
}
