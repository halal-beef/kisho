#include <drivers/dmc/dmc_diagnostics.h>
#include <drivers/dmc/dmc_phy_regs.h>
#include <drivers/dmc/dmc_poll.h>
#include <drivers/dmc/dmc_training.h>

int dmc_training_poll_prbs(const dmc_training_config_t *config, uint32_t channel, uint32_t training_type)
{
	dmc_poll_runtime_t runtime = { 1, dmc_poll_timeout, config->diagnostics };
	dmc_poll_request_t request = {
		.channel = channel,
		.address = DMC_PHY_CH0_BASE + channel * 0x100000 + 0x684,
		.expected = 1,
		.mask = 1,
		.shift = 0,
		.failure_code = 0x11,
		.file = "../src/common/training/training.c",
		.function = "do_prbs_training",
		.line = training_type == 0x80 ? 0x203 : 0x205
	};

	return dmc_poll_register(&request, &runtime);
}

int64_t dmc_training_poll_status(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, uint32_t training_type)
{
	uint32_t write = training_type == 4;
	dmc_poll_runtime_t runtime = { 1, dmc_poll_timeout, config->diagnostics };
	dmc_poll_request_t request = {
		.channel = channel,
		.address = DMC_PHY_CH0_BASE + channel * 0x100000 + 0xe8,
		.expected = 0,
		.mask = 0xffff,
		.shift = 0,
		.failure_code = rank + 13 + write * 2,
		.file = "../src/phy/phy_v9r1.c",
		.function = "phy_status_training",
		.line = 0x86 + write * 3
	};

	if (dmc_poll_register(&request, &runtime) != 0)
		return -1;

	request.address += 4;
	request.mask = 3;
	request.line += 1;

	return dmc_poll_register(&request, &runtime);
}
