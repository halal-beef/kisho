#pragma once

#define PMU_BASE 0x15860000

#define PMU_RESET_STATUS      (PMU_BASE + 0x0404)
#define PMU_WAKEUP_STATUS     (PMU_BASE + 0x3950)
#define PMU_INFORM1           (PMU_BASE + 0x0804)
#define PMU_SYSIP_DAT3        (PMU_BASE + 0x081c)
#define PMU_DNC_CPU1_OUT      (PMU_BASE + 0x3020)
#define PMU_MIF_OUT           (PMU_BASE + 0x3820)
#define PMU_SYSTEM_OUT        (PMU_BASE + 0x3a20)
#define PMU_PS_HOLD           (PMU_BASE + 0x030c)
#define PMU_DEBUG             (PMU_BASE + 0x0a00)
#define PMU_APM_OUT           (PMU_BASE + 0x18a0)
#define PMU_DREX_CALIBRATION0 (PMU_BASE + 0x09a0)
#define PMU_DREX_CALIBRATION7 (PMU_BASE + 0x09bc)
#define PMU_DEBUGCORE_OUT     (PMU_BASE + 0x32a0)
#define PMU_INFORM11          (PMU_BASE + 0x085c)

#define RESET_WARM            (1 << 28)
#define RESET_LITTLE_WDT      (1 << 24)
#define RESET_APM_WDT         (1 << 20)
#define INFORM1_WARM_MARKER   0x00000bad
