#pragma once

#include <stddef.h>
#include <stdint.h>

typedef enum {
	BOOT_SDMMC_CH2 = 0x00,
	BOOT_EMMC = 0x14,
	BOOT_UFS = 0x20,
	BOOT_USB = 0x40,
	BOOT_UNKNOWN = 0xff
} boot_device_t;

typedef struct {
	uint32_t image_base_addr;
	uint32_t image_size;
	uint32_t secure_context_base;
	uint32_t signature_size;
	union {
		struct {
			uint32_t physical_block_offset;
			uint32_t block_count;
			uint32_t load_address;
		};
		/* eMMC omits the starting block in the SMC descriptor. */
		struct {
			uint32_t block_count;
			uint32_t load_address;
		} emmc;
	};
} image_descriptor_t;

uint32_t boot_get_second_boot_selector(void);
boot_device_t boot_detect_second_device(void);
int boot_load_next_stage(boot_device_t device);
int boot_request_coldboot(boot_device_t device);
void boot_request_warmboot(void);
int boot_publish_debug_log(void);
int boot_stage_sleepgo(void);
