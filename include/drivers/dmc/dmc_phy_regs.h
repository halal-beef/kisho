#pragma once

#include <stddef.h>
#include <stdint.h>

#define DMC_PHY_CH0_BASE 					0x1bc50000
#define DMC_PHY_CH1_BASE 					0x1bd50000
#define DMC_PHY_CH2_BASE 					0x1be50000
#define DMC_PHY_CH3_BASE 					0x1bf50000
#define DMC_PHY_COMMON_BASE 				0x1a350000

#define DMC_PHY_OFFSETD_CON0_OFFSET    		0x50
#define DMC_PHY_CAL_CON0_OFFSET 	   		0x04
#define DMC_PHY_CAL_CON3_OFFSET 	   		0x10
#define DMC_PHY_SCHD_TRAIN_CON0_OFFSET 		0xa24
#define DMC_PHY_DVFS_CON_OFFSET 	   		0x0b8
#define DMC_PHY_DVFS0_CON3_OFFSET 	   		0x0d4
#define DMC_PHY_DVFS1_CON3_OFFSET 	   		0x0d8
#define DMC_PHY_ZQ_CON9_OFFSET 	       		0x3ec
#define DMC_PHY_IO_DUTY_CTRL5_OFFSET   		0x9fc
#define DMC_PHY_CAL_WR_PATTERN_CON0_OFFSET 	0x098
#define DMC_PHY_CAL_RD_PATTERN_CON0_OFFSET 	0x0ac
#define DMC_PHY_OP_CODE_RDC_OFFSET 			0xa7c
#define DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET 	0x93c
#define DMC_PHY_MDLL_CON0_OFFSET 			0xb0
#define DMC_PHY_MDLL_CON1_OFFSET 			0xb4
#define DMC_PHY_OFFSETR_CON0_OFFSET 		0x20
#define DMC_PHY_OFFSETW_CON0_OFFSET 		0x30
#define DMC_PHY_OFFSET_DQ_CON0_OFFSET 		0x3c

static inline uintptr_t dmc_phy_base(uint32_t channel)
{
	static const uintptr_t bases[5] = { DMC_PHY_CH0_BASE, DMC_PHY_CH1_BASE,
					    				DMC_PHY_CH2_BASE, DMC_PHY_CH3_BASE,
					    				DMC_PHY_COMMON_BASE };

	return channel < 5 ? bases[channel] : 0;
}
