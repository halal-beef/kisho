#include <drivers/dmc/dmc_poll.h>
#include <drivers/mct/mct.h>
#include <arch/mmio.h>

int dmc_poll_register(const dmc_poll_request_t *request, void *context)
{
	const dmc_poll_runtime_t *runtime = context;
	dmc_poll_failure_t failure;
	uint32_t first_channel;
	uint32_t last_channel;
	uint32_t channel;
	uint32_t shift;
	uint32_t mask;
	int status = -1;

	if (request == 0 || runtime == 0 || runtime->timeout == 0 || request->channel > 4 || request->address > 0xffffffff || (request->address & 3) != 0 || (request->channel == 4 && request->address > 0xffcfffff))
		return -2;

	first_channel = request->channel == 4 ? 0 : request->channel;
	last_channel = request->channel == 4 ? 3 : request->channel;
	shift = request->shift & 31;
	mask = request->mask << shift;
	failure.request = request;
	failure.expected = request->expected << shift;
	failure.detail = (uint8_t)(request->failure_code - (request->failure_code == 13 || request->failure_code == 14 ? 13 : 15));

	for (channel = first_channel; channel <= last_channel; ++channel) {
		uint64_t current = 0;
		uint64_t deadline = 1;

		failure.channel = channel;
		failure.address = request->address + (request->channel == 4 ? (uintptr_t)channel * 0x100000 : 0);
		failure.sample = 0;
		failure.observed = 0;

		if (runtime->mct_available != 0) {
			mct_ensure_running();
			current = mct_read();
			deadline = current + MCT_FREQUENCY_HZ;
		}

		status = -1;

		while (current < deadline) {
			failure.sample = readl(failure.address);
			failure.observed = failure.sample & mask;

			if (failure.observed == failure.expected) {
				status = 0;
				break;
			}

			if (runtime->mct_available != 0)
				current = mct_read();
		}

		if (status != 0)
			runtime->timeout(&failure, runtime->context);
	}

	return status;
}
