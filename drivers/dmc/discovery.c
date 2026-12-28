#include <drivers/dmc/dmc_dram.h>

int dmc_identify_dram(dmc_dram_info_t *info, uint64_t *size, uint32_t *mismatch)
{
	int rank_mask;
	int status;

	if (info == 0 || size == 0 || mismatch == 0)
		return -1;

	rank_mask = dmc_dram_read_info_live(info);

	if (rank_mask < 0)
		return rank_mask;

	status = dmc_dram_verify_info_live((uint32_t)rank_mask, mismatch);
	*size = dmc_dram_calculate_size(info);

	return status;
}
