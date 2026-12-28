#include <drivers/chipid/chipid.h>
#include <drivers/dmc/dmc_layout.h>
#include <arch/mmio.h>
#include <drivers/dmc/retention.h>

static uint32_t training_header_erase_pending __attribute__((section(".data.boot_retained"))) = 1;

void dmc_training_cache_erase_header(void)
{
	volatile uint8_t *cache = (void *)DMC_TRAINING_CACHE_BASE;
	uint32_t index;

	if (training_header_erase_pending == 1) {
		for (index = 0; index < 0x190; ++index)
			cache[index] = 0;

		training_header_erase_pending = 0;
	}
}

int dmc_training_cache_needs_update(uint32_t training_frequency_mhz)
{
	volatile uint8_t *cache = (void *)DMC_TRAINING_CACHE_BASE;
	volatile uint32_t *metadata = (void *)DMC_TRAINING_METADATA_BASE;
	volatile uint8_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;
	uint32_t required = 0;
	uint32_t lot_id;
	uint32_t lot_xy;

	if (readq(cache) != readq(context) || metadata[0] != 0xac8338a9)
		required = 1;

	lot_id = chipid_unique_low();

	if (readl(cache + 8) != lot_id)
		required = 1;

	lot_xy = chipid_unique_high();

	if (readl(cache + 12) != lot_xy || readl(cache + 16) != readl(context + 0x28) || readl(cache + 24) != training_frequency_mhz)
		required = 1;

	if (required != 0) {
		dmc_training_cache_erase_header();
		metadata[0] = 0;
		metadata[1] = 0;
	}

	return (int)required;
}

int dmc_check_training_cache(volatile uint8_t *cache, uint32_t cache_size, volatile uint32_t *expected_checksum, volatile uint64_t *metadata_words)
{
	uint32_t checksum;
	uint32_t index;

	if (cache == 0 || expected_checksum == 0 || metadata_words == 0 || cache_size != DMC_TRAINING_CACHE_SIZE)
		return -1;

	checksum = 0;

	for (index = 0; index < cache_size; ++index) {
		uint32_t value = cache[index];
		uint32_t shift = index & 7;
		uint32_t rotated = (value << (8 - shift)) | (value >> shift);

		checksum ^= rotated;
	}

	if (*expected_checksum != checksum)
		*metadata_words = 0;

	return 0;
}

void dmc_check_training_data(void)
{
	volatile uint8_t *cache = (volatile uint8_t *)DMC_TRAINING_CACHE_BASE;
	volatile uint32_t *expected_checksum = (volatile uint32_t *)DMC_TRAINING_CHECKSUM_BASE;
	volatile uint64_t *metadata_words = (volatile uint64_t *)DMC_TRAINING_METADATA_BASE;

	dmc_check_training_cache(cache, DMC_TRAINING_CACHE_SIZE, expected_checksum, metadata_words);
}
