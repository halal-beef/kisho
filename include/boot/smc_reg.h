#pragma once

#include <arch/smc.h>
#include <boot/smc_ids.h>

static inline uint32_t smc_read_reg(uint64_t selector)
{
	smc_result_t result = { 0 };

	smc_call(SMC_CMD_REG, selector, 0, 0, &result);
	return result.x2;
}

/* Stock sign-extends fixed SFR selectors and zero-extends indexed ones. */
static inline uint32_t smc_read_sfr(uint32_t address)
{
	return smc_read_reg((int32_t)SMC_REG_ID_SFR_R(address));
}

static inline uint32_t smc_read_sfr_indexed(uint32_t address)
{
	return smc_read_reg(SMC_REG_ID_SFR_R(address));
}
