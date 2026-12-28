#include <drivers/mct/mct.h>
#include <drivers/pmic/pmic.h>
#include <drivers/pmic/pmic_regs.h>
#include <drivers/speedy/speedy.h>
#include <drivers/speedy/speedy_regs.h>

static int pmic_update(uintptr_t base, uint32_t slave, uint8_t reg, uint8_t clear_mask, uint8_t set_mask)
{
	uint8_t value;

	if (speedy_read(base, slave, reg, &value) != 0)
		return -1;

	value = (uint8_t)((value & (uint8_t)~clear_mask) | set_mask);
	return speedy_write(base, slave, reg, value);
}

int pmic_early_init(void)
{
	uint8_t cap_select;
	uint8_t value;

	if (speedy_init(SPEEDY0_BASE) != 0 || speedy_init(SPEEDY1_BASE) != 0)
		return -1;

	if (pmic_update(SPEEDY0_BASE, PMIC_S2MPS19_PM_SLAVE, PMIC_S2MPS19_RTC_BUF, 0, 0x05) != 0 || pmic_update(SPEEDY0_BASE, PMIC_S2MPS19_RTC_SLAVE, PMIC_S2MPS19_RTC_REG_1B, 0xc0, 0) != 0 || pmic_update(SPEEDY1_BASE, PMIC_S2MPS22_PM_SLAVE, PMIC_S2MPS22_CTRL1, 0x80, 0) != 0 || pmic_update(SPEEDY0_BASE, PMIC_S2MPS19_PM_SLAVE, PMIC_S2MPS19_CTRL3, 0, 0x40) != 0 || pmic_update(SPEEDY1_BASE, PMIC_S2MPS22_PM_SLAVE, PMIC_S2MPS22_CTRL1, 0, 0x40) != 0)
		return -1;

	if (speedy_read(SPEEDY0_BASE, PMIC_S2MPS19_RTC_SLAVE, PMIC_S2MPS19_RTC_CAP_SEL, &cap_select) != 0)
		return -1;
	if ((cap_select & 0xf0) == 0xf0)
		return 0;

	if (mct_prepare_delay() != 0)
		return -1;

	if (speedy_read(SPEEDY0_BASE, PMIC_S2MPS19_PM_SLAVE, PMIC_S2MPS19_ETC_OTP, &value) != 0 || speedy_write(SPEEDY0_BASE, PMIC_S2MPS19_PM_SLAVE, PMIC_S2MPS19_ETC_OTP, (uint8_t)(value | 0x40)) != 0)
			return -1;

	mct_udelay(300000);

	if (speedy_read(SPEEDY0_BASE, PMIC_S2MPS19_PM_SLAVE, PMIC_S2MPS19_ETC_OTP, &value) != 0)
		return -1;

	return speedy_write(SPEEDY0_BASE, PMIC_S2MPS19_PM_SLAVE, PMIC_S2MPS19_ETC_OTP, (uint8_t)(value & 0xbf));
}
