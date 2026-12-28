#include <drivers/chipid/chipid.h>
#include <drivers/dmc/dmc_dram.h>
#include <drivers/dmc/dmc_layout.h>
#include <drivers/dmc/dmc_mc.h>
#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_timing.h>
#include <drivers/ect/ect.h>
#include <core/memory.h>
#include <arch/mmio.h>

static const uint16_t dram_density_megabytes[7] = { 256, 384, 512, 768, 1024, 1536, 2048 };

static int dram_mr_selection_valid(const dmc_timing_selection_t *selection)
{
	return selection != 0 && selection->dram_mr != 0 && selection->dram_mr->timing_parameter != 0 && selection->ect_level < selection->dram_mr->num_of_level && selection->mr_count <= selection->dram_mr->num_of_timing_param;
}

uint32_t dmc_dram_lookup_mr(const dmc_timing_selection_t *selection, uint8_t mr_index)
{
	uint32_t index;
	uint32_t record;

	if (!dram_mr_selection_valid(selection))
		return 0xffffffff;

	for (index = 0; index < selection->mr_count; ++index) {
		if (ect_timing_entry_read32(selection->dram_mr, selection->ect_level, index, &record) != 0)
			return 0xffffffff;

		if (((record >> 8) & 0xff) == mr_index)
			return record & 0xff;
	}

	return 0xffffffff;
}

int dmc_dram_preset(const dmc_timing_selection_t *selection, uint32_t fsp_op, uint32_t fsp_wr)
{
	uint32_t index;
	uint32_t record;
	uint32_t mr16;

	if (!dram_mr_selection_valid(selection))
		return -1;

	mr16 = dmc_dram_lookup_mr(selection, 0x10);

	if (dmc_mc_command_mode_write(4, selection->rank_mask, 0x10, (mr16 & 0xf0) | ((fsp_op & 3) << 2) | (fsp_wr & 3)) != 0)
		return -1;

	for (index = 0; index < selection->mr_count; ++index) {
		uint32_t mr_index;

		if (ect_timing_entry_read32(selection->dram_mr, selection->ect_level, index, &record) != 0)
			return -1;

		mr_index = (record >> 8) & 0xff;

		if (mr_index == 0x10)
			continue;

		if (dmc_mc_command_mode_write(4, selection->rank_mask, mr_index, record & 0xff) != 0)
			return -1;
	}

	return 0;
}

int dmc_dram_examine_mrw(uint32_t mismatch_masks[4])
{
	uint32_t channel;
	uint32_t rank;
	uint32_t bit;
	uint32_t global_bit_position;
	uint32_t mismatches;

	if (mismatch_masks == 0)
		return DMC_MRW_PROBE_INVALID;

	mismatch_masks[0] = 0;
	mismatch_masks[1] = 0;
	mismatch_masks[2] = 0;
	mismatch_masks[3] = 0;
	global_bit_position = 0x20;

	for (channel = 0; channel < 4; ++channel) {
		for (rank = 1; rank <= 2; ++rank) {
			int saved_value = dmc_mc_command_mode_read(channel, rank, 0x0e);

			if (dmc_phy_dll_resync(channel) != 0)
				return DMC_MRW_PROBE_INVALID;

			for (bit = 0; bit < 8; ++bit) {
				uint32_t position = global_bit_position - bit - 1;
				uint32_t walking_one = (uint32_t)1 << bit;
				int readback;
				uint32_t mask_index = rank - 1;

				if (dmc_mc_command_mode_write(channel, rank, 0x0e, walking_one) != 0 || dmc_phy_dll_resync(channel) != 0)
					return DMC_MRW_PROBE_INVALID;

				readback = dmc_mc_command_mode_read(channel, rank, 0x0e);

				if (dmc_phy_dll_resync(channel) != 0)
					return DMC_MRW_PROBE_INVALID;

				if ((uint32_t)readback != walking_one)
					mismatch_masks[mask_index] |= (uint32_t)1 << position;
			}

			if (dmc_mc_command_mode_write(channel, rank, 0x0e, (uint8_t)saved_value) != 0 || dmc_phy_dll_resync(channel) != 0)
				return DMC_MRW_PROBE_INVALID;
		}

		global_bit_position -= 8;
	}

	mismatches = mismatch_masks[0] | mismatch_masks[1] | mismatch_masks[2] | mismatch_masks[3];

	return mismatches == 0 ? DMC_MRW_PROBE_MATCH : DMC_MRW_PROBE_MISMATCH;
}

static uint8_t dram_read_mr(uint32_t channel, uint32_t rank, uint32_t mode_register)
{
	return (uint8_t)dmc_mc_command_mode_read(channel, rank, mode_register);
}

static void dram_compose_ect_keys(dmc_dram_info_t *info, const uint32_t revisions[4])
{
	uint32_t channel;

	for (channel = 0; channel < 4; ++channel) {
		uint64_t key = (uint64_t)(info->rank_mask_by_channel[channel] & 0xf) << 4;

		key |= (uint64_t)info->mr5[channel][0] << 8;
		key |= (uint64_t)((info->mr8[channel][1] >> 6) & 3) << 16;
		key |= (uint64_t)((info->mr8[channel][1] >> 2) & 0xf) << 20;
		key |= (uint64_t)((info->mr8[channel][0] >> 6) & 3) << 24;
		key |= (uint64_t)((info->mr8[channel][0] >> 2) & 0xf) << 28;
		key |= (uint64_t)info->mr6[channel][0] << 32;
		key |= (uint64_t)info->mr7[channel][0] << 40;
		key |= (uint64_t)(revisions[channel] & 0xf) << 48;

		if (info->mr5[channel][0] == 1) {
			key |= (uint64_t)(info->mr32[channel] & 1) << 52;
			key |= (uint64_t)(info->mr31[channel] & 1) << 56;
		}

		info->ect_key[channel] = key;
	}
}

static int dram_read_info(dmc_dram_info_t *info, uint32_t soc_main_revision, uint32_t live_revision)
{
	uint32_t channel;
	uint32_t rank_index;
	uint32_t revisions[4];

	if (info == 0)
		return DMC_MRW_PROBE_INVALID;

	memset(info, 0, sizeof(*info));

	for (channel = 0; channel < 4; ++channel) {
		uint32_t channel_rank_mask = 0;

		for (rank_index = 0; rank_index < 2; ++rank_index) {
			uint32_t rank = rank_index + 1;

			if (dmc_phy_dll_resync(channel) != 0)
				return DMC_MRW_PROBE_INVALID;

			info->mr5[channel][rank_index] = dram_read_mr(channel, rank, 0x05);

			if (info->mr5[channel][rank_index] == 0)
				continue;

			if (dmc_phy_dll_resync(channel) != 0)
				return DMC_MRW_PROBE_INVALID;

			info->mr6[channel][rank_index] = dram_read_mr(channel, rank, 0x06);

			if (dmc_phy_dll_resync(channel) != 0)
				return DMC_MRW_PROBE_INVALID;

			info->mr7[channel][rank_index] = dram_read_mr(channel, rank, 0x07);

			if (dmc_phy_dll_resync(channel) != 0)
				return DMC_MRW_PROBE_INVALID;

			info->mr8[channel][rank_index] = dram_read_mr(channel, rank, 0x08);

			if (dmc_phy_dll_resync(channel) != 0)
				return DMC_MRW_PROBE_INVALID;

			channel_rank_mask = rank_index == 0 ? 1 : 3;
		}

		info->rank_mask_by_channel[channel] = channel_rank_mask;
		info->rank_mask = channel_rank_mask;

		if (info->mr5[channel][0] == 1) {
			if (dmc_phy_dll_resync(channel) != 0)
				return DMC_MRW_PROBE_INVALID;

			info->mr32[channel] = dram_read_mr(channel, 3, 0x32);

			if (dmc_phy_dll_resync(channel) != 0)
				return DMC_MRW_PROBE_INVALID;

			if (dmc_phy_dll_resync(channel) != 0)
				return DMC_MRW_PROBE_INVALID;

			info->mr31[channel] = dram_read_mr(channel, 3, 0x31);

			if (dmc_phy_dll_resync(channel) != 0)
				return DMC_MRW_PROBE_INVALID;
		}

		revisions[channel] = live_revision ? chipid_main_rev() : soc_main_revision;
	}

	dram_compose_ect_keys(info, revisions);

	return (int)info->rank_mask;
}

int dmc_dram_read_info(dmc_dram_info_t *info, uint32_t soc_main_revision)
{
	return dram_read_info(info, soc_main_revision, 0);
}

int dmc_dram_read_info_live(dmc_dram_info_t *info)
{
	return dram_read_info(info, 0, 1);
}

static uint64_t dram_read_verification_record(uint32_t channel, uint32_t rank)
{
	uint8_t mr5;
	uint8_t mr6;
	uint8_t mr7;
	uint8_t mr8;
	uint8_t mr31 = 0;
	uint8_t mr32 = 0;

	if (dmc_phy_dll_resync(channel) != 0)
		return 0;

	mr5 = dram_read_mr(channel, rank, 0x05);

	if (dmc_phy_dll_resync(channel) != 0)
		return 0;

	mr6 = dram_read_mr(channel, rank, 0x06);

	if (dmc_phy_dll_resync(channel) != 0)
		return 0;

	mr7 = dram_read_mr(channel, rank, 0x07);

	if (dmc_phy_dll_resync(channel) != 0)
		return 0;

	mr8 = dram_read_mr(channel, rank, 0x08);

	if (dmc_phy_dll_resync(channel) != 0)
		return 0;

	if (mr5 == 1) {
		mr31 = dram_read_mr(channel, rank, 0x31);

		if (dmc_phy_dll_resync(channel) != 0)
			return 0;

		mr32 = dram_read_mr(channel, rank, 0x32);

		if (dmc_phy_dll_resync(channel) != 0)
			return 0;
	}

	return (uint64_t)mr8 | ((uint64_t)mr7 << 8) | ((uint64_t)mr6 << 16) | ((uint64_t)mr5 << 24) | ((uint64_t)mr32 << 48) |
	       ((uint64_t)mr31 << 56);
}

static int dram_verify_info(uint32_t rank_mask, uint32_t *mismatch_bitmap, uint32_t retained)
{
	uint64_t records[4][2];
	uint32_t channel;
	uint32_t rank_index;
	uint32_t rank_count;
	uint32_t mismatch = 0;

	if (mismatch_bitmap == 0 || rank_mask > 3)
		return DMC_MRW_PROBE_INVALID;

	rank_count = rank_mask == 3 ? 2 : rank_mask;

	for (channel = 0; channel < 4; ++channel)
		for (rank_index = 0; rank_index < 2; ++rank_index) {
			records[channel][rank_index] = dram_read_verification_record(channel, rank_index + 1);

			if (retained != 0) {
				volatile uint8_t *record = (void *)(uintptr_t)(DMC_CONTEXT_BASE + 0x100 + channel * 16 + rank_index * 8);
				uint64_t value = records[channel][rank_index];
				uint32_t byte;

				for (byte = 0; byte < 4; ++byte)
					record[byte] = (uint8_t)(value >> (byte * 8));

				if ((uint8_t)(value >> 24) == 1) {
					record[6] = (uint8_t)(value >> 48);
					record[7] = (uint8_t)(value >> 56);
				}

				records[channel][rank_index] = readq(record);
			}
		}

	for (channel = 0; channel < 4; ++channel) {
		for (rank_index = 0; rank_index < rank_count; ++rank_index) {
			uint32_t bit = (32 - channel * 8 - (4 << rank_index)) & 31;

			if (records[channel][rank_index] != records[0][rank_index])
				mismatch |= (uint32_t)1 << bit;
		}
	}

	*mismatch_bitmap = mismatch;

	if (retained != 0) {
		writel(mismatch, DMC_CONTEXT_BASE + 0xf0);
		writel(0, DMC_CONTEXT_BASE + 0xf4);
	}

	return mismatch == 0 ? DMC_MRW_PROBE_MATCH : DMC_MRW_PROBE_MISMATCH;
}

int dmc_dram_verify_info(uint32_t rank_mask, uint32_t *mismatch_bitmap)
{
	return dram_verify_info(rank_mask, mismatch_bitmap, 0);
}

int dmc_dram_verify_info_live(uint32_t rank_mask, uint32_t *mismatch_bitmap)
{
	return dram_verify_info(rank_mask, mismatch_bitmap, 1);
}

uint64_t dmc_dram_calculate_size(const dmc_dram_info_t *info)
{
	uint64_t total_megabytes = 0;
	uint32_t channel;
	uint32_t rank;

	if (info == 0)
		return 0;

	for (channel = 0; channel < 4; ++channel) {
		for (rank = 0; rank < 2; ++rank) {
			uint32_t density;
			uint32_t organization;
			uint32_t size_megabytes;

			if (info->mr5[channel][rank] == 0)
				continue;

			density = (uint32_t)(info->ect_key[channel] >> (rank == 0 ? 28 : 20)) & 0xf;
			organization = (uint32_t)(info->ect_key[channel] >> (rank == 0 ? 24 : 16)) & 0xf;
			size_megabytes = density < 7 ? dram_density_megabytes[density] : 0;

			if (organization == 1)
				size_megabytes *= 2;

			total_megabytes += size_megabytes;
		}
	}

	return total_megabytes * ((uint64_t)0x100000);
}
