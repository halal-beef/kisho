#include <drivers/dmc/dmc_vref_algo.h>

#define SWEEP_ROW_SIZE 0x82
#define SWEEP_LANE_STRIDE 0x10

static const uint8_t *sweep_sample(const uint8_t *data, uint32_t ch, uint32_t rank, uint32_t step)
{
	return data + ((ch * 2 + rank) * SWEEP_LANE_STRIDE) + step * SWEEP_ROW_SIZE;
}

int dmc_vref_cal_average(uint32_t ch, uint32_t rank_count, const uint8_t *sweep_data, const uint8_t *vref_info, dmc_vref_rank_result_t *rank_results)
{
	uint32_t rank;
	uint32_t step_count;

	if (sweep_data == 0 || vref_info == 0 || rank_results == 0 || rank_count > 2)
		return -1;

	step_count = vref_info[0xc];

	for (rank = 0; rank < rank_count; ++rank) {
		uint32_t sum = rank_results[rank].average_vwm;
		uint32_t pass_count = 0;
		uint32_t step;

		for (step = 0; step < step_count; ++step) {
			const uint8_t *sample = sweep_sample(sweep_data, ch, rank, step);
			int16_t vwm;

			if (sample[2] == 1)
				continue;

			vwm = (int16_t)((uint16_t)sample[4] | ((uint16_t)sample[5] << 8));
			sum += (uint32_t)(int32_t)vwm;
			++pass_count;
		}

		rank_results[rank].average_vwm = pass_count == 0 ? 0 : sum / pass_count;
	}

	return 0;
}

int dmc_vref_find_best(uint32_t ch, uint32_t rank_count, uint32_t rank_mask, const uint8_t *sweep_data, const uint8_t *vref_info, dmc_vref_rank_result_t *rank_results)
{
	uint32_t rank;
	uint32_t step_count;

	if (sweep_data == 0 || vref_info == 0 || rank_results == 0 || rank_count > 2)
		return 1;

	step_count = vref_info[0xc];

	for (rank = 0; rank < rank_count; ++rank) {
		uint32_t step;
		uint32_t found_left = 0;
		uint32_t found_right = 0;

		for (step = 0; step < step_count; ++step) {
			const uint8_t *sample = sweep_sample(sweep_data, ch, rank, step);
			int16_t vwm = (int16_t)((uint16_t)sample[4] | ((uint16_t)sample[5] << 8));
			uint32_t sample_vwm = (uint32_t)(int32_t)vwm;
			uint8_t vref = sweep_data[step * SWEEP_ROW_SIZE];

			if (sample[2] != 0 || sample_vwm < rank_results[rank].average_vwm)
				continue;

			if (found_left == 0) {
				rank_results[rank].left = vref;
				found_left = 1;
				--step;
			} else {
				rank_results[rank].right = vref;
				found_right = 1;
			}
		}

		if (found_left == 0 || found_right == 0)
			return 1;

		if (vref_info[0] == 0) {
			rank_results[rank].vref = (uint8_t)(((uint32_t)rank_results[rank].left + (uint32_t)rank_results[rank].right * 4) * 2 / 10);
		} else {
			rank_results[rank].vref = (uint8_t)(((uint32_t)rank_results[rank].left * 2 + (uint32_t)rank_results[rank].right * 3) / 5);
		}
	}

	if (rank_mask == 3 && rank_count == 1)
		rank_results[1].vref = rank_results[0].vref;

	return 0;
}

void dmc_vref_find_window_intersection(const uint8_t *pattern_runs, uint8_t *intersection, uint32_t run_count)
{
	uint32_t pair;

	if (pattern_runs == 0 || intersection == 0)
		return;

	for (pair = 0; pair < 2; ++pair) {
		uint32_t lane;

		for (lane = 0; lane < 9; ++lane) {
			uint32_t offset = pair * 2 + lane * 4;
			uint16_t minimum = 0;
			uint16_t maximum_minimum = 0;
			uint16_t width;
			uint32_t run;

			for (run = 0; run < run_count; ++run) {
				const uint8_t *source = pattern_runs + run * 0x6c + offset;
				uint16_t source_minimum = (uint16_t)source[0] | ((uint16_t)source[1] << 8);
				uint16_t source_maximum = (uint16_t)source[0x48] | ((uint16_t)source[0x49] << 8);

				if (maximum_minimum < source_maximum)
					maximum_minimum = source_maximum;

				if (source_minimum < minimum || minimum == 0)
					minimum = source_minimum;
			}

			intersection[offset] = (uint8_t)minimum;
			intersection[offset + 1] = (uint8_t)(minimum >> 8);
			intersection[0x24 + offset] = (uint8_t)maximum_minimum;
			intersection[0x25 + offset] = (uint8_t)(maximum_minimum >> 8);

			width = (uint16_t)(minimum - maximum_minimum);
			intersection[0x48 + offset] = (uint8_t)width;
			intersection[0x49 + offset] = (uint8_t)(width >> 8);
		}
	}
}

int dmc_vref_fill_window(uint32_t ch, uint32_t rank, uint32_t step, int32_t save_dq, uint8_t *sweep_data, uint8_t *intersection)
{
	uint8_t *sample;
	int32_t byte_index;
	int32_t selected;
	uint32_t pair;

	if (sweep_data == 0 || intersection == 0 || ch >= 4 || rank >= 2 || step >= 64)
		return -1;

	sample = sweep_data + ((ch * 2 + rank) * 0x10) + step * 0x82;
	selected = save_dq & 7;

	if (save_dq < 0)
		selected = (selected - 1) | ~7;

	byte_index = selected * 2 + save_dq / 8;
	sample[6] = *(intersection + 0x24 + byte_index * 2);
	sample[7] = *(intersection + 0x25 + byte_index * 2);
	sample[8] = *(intersection + byte_index * 2);
	sample[9] = *(intersection + byte_index * 2 + 1);

	for (pair = 0; pair < 2; ++pair) {
		uint32_t lane;
		uint16_t minimum = 0;

		for (lane = 0; lane < 9; ++lane) {
			const uint8_t *source = intersection + pair * 2 + lane * 4 + 0x48;
			uint16_t width = (uint16_t)source[0] | ((uint16_t)source[1] << 8);

			if (lane == 0 || (int32_t)width < (int16_t)minimum)
				minimum = width;

			if ((int16_t)minimum < 1) {
				sample[4] = 0;
				sample[5] = 0;
				sample[2] = 1;

				return -1;
			}
		}

		/* Stock leaves the final row's minimum in the sample. */
		sample[4] = (uint8_t)minimum;
		sample[5] = (uint8_t)(minimum >> 8);
	}

	return 0;
}
