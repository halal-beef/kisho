#pragma once

#define PMIC_S2MPS19_PM_SLAVE  1
#define PMIC_S2MPS19_RTC_SLAVE 2
#define PMIC_S2MPS22_PM_SLAVE  1

#define PMIC_S2MPS19_RTC_BUF     0x13
#define PMIC_S2MPS19_CTRL3       0x16

/* Fields aren't documented, best guess. */
#define PMIC_S2MPS19_ETC_OTP     0x18
#define PMIC_S2MPS19_RTC_REG_1B  0x1b
#define PMIC_S2MPS19_RTC_CAP_SEL 0x03
#define PMIC_S2MPS22_CTRL1       0x13
