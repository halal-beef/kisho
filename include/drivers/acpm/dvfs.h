#pragma once

#include <drivers/acpm/asv.h>
#include <drivers/ect/ect.h>
#include <stddef.h>
#include <stdint.h>

#define DVFS_MAX_LEVELS 64
#define MIF_DVFS_MAX_LEVELS DVFS_MAX_LEVELS
#define DVFS_UNSET 0xffffffff

#define FVMAP_DOMAIN_COUNT 16
#define FVMAP_HEADER_BYTES 24
#define FVMAP_PREFIX_SIZE (FVMAP_DOMAIN_COUNT * FVMAP_HEADER_BYTES)
#define FVMAP_MAX_BYTES 0x10000
#define APM_SFR_ALIAS 0x90000000
#define FVMAP_UNAVAILABLE (-2)

/* Member indices in the Exynos9830 MIF frequency table. */
#define DVFS_MIF_MUX_CLKCMU_CORE_BUS 2
#define DVFS_MIF_DIV_CLKCMU_CORE_BUS 4

typedef enum {
	DVFS_MIF,
	DVFS_INT,
	DVFS_CPUCL0,
	DVFS_CPUCL1,
	DVFS_CPUCL2,
	DVFS_NPU,
	DVFS_DISP,
	DVFS_DSP,
	DVFS_AUD,
	DVFS_CP,
	DVFS_G3D,
	DVFS_INTCAM,
	DVFS_CAM,
	DVFS_TNR,
	DVFS_DNC,
	DVFS_MFC
} dvfs_domain_t;

typedef struct {
	uint8_t dvfs_type;
	uint8_t num_of_lv;
	uint8_t num_of_members;
	uint8_t num_of_pll;
	uint8_t num_of_mux;
	uint8_t num_of_div;
	uint16_t gearratio;
	uint8_t init_lv;
	uint8_t num_of_gate;
	uint8_t reserved[2];
	uint16_t block_addr[3];
	uint16_t o_members;
	uint16_t o_ratevolt;
	uint16_t o_tables;
} fvmap_header_t;

typedef struct {
	uint32_t address;
	uint16_t lock_offset;
	uint16_t level_count;
} fvmap_pll_header_t;

typedef struct {
	uint32_t rate;
	uint32_t voltage;
} fvmap_rate_volt_t;

typedef struct {
	uint8_t *data;
	uint32_t capacity;
	uint32_t used;
	uint32_t next_domain;
	uint32_t init_level;
	uint32_t mif_max_frequency_mhz;
	uint32_t mif_max_level;
	uint32_t mif_boot_level;
	uint32_t cpucl2_asv_group;
} fvmap_builder_t;

typedef struct {
	uint32_t boot_rate_khz;
	uint32_t boot_level;
	uint32_t voltage_group;
	uint32_t asv_table_version;
	uint32_t num_levels;
	fvmap_rate_volt_t levels[DVFS_MAX_LEVELS];
} domain_dvfs_table_t;

typedef struct {
	uint32_t max_frequency_mhz;
	uint32_t boot_frequency_mhz;
	uint32_t max_level;
	uint32_t boot_level;
	uint32_t voltage_group;
	uint32_t asv_table_version;
	uint32_t num_levels;
	uint32_t voltage_uv[MIF_DVFS_MAX_LEVELS];
} mif_dvfs_table_t;

const char *acpm_dvfs_domain_name(dvfs_domain_t domain, int is_evt1);
int acpm_fvmap_init(fvmap_builder_t *builder, uint8_t *arena, uint32_t arena_size);
int acpm_fvmap_append(fvmap_builder_t *builder, const ect_image_view_t *ect, const asv_fuses_t *fuses, int usb_boot, int is_evt1);
int acpm_fvmap_finish(fvmap_builder_t *builder, uint8_t *trailer, uint32_t trailer_size);
int acpm_build_nonpll_dvfs_table(const ect_image_view_t *ect, const asv_fuses_t *fuses, dvfs_domain_t domain, int is_evt1, domain_dvfs_table_t *table);
int acpm_build_cpupll_dvfs_table(const ect_image_view_t *ect, const asv_fuses_t *fuses, dvfs_domain_t domain, int is_evt1, domain_dvfs_table_t *table);
int acpm_cpupll_spline_voltage(const uint32_t frequencies_mhz[4], const uint32_t voltages_uv[4], uint32_t frequency_mhz, uint32_t *voltage_uv);
int32_t acpm_cpupll_minmax_value(uint32_t domain_id, uint32_t frequency_mhz);

/* Reproduces the stock MIF branch of build_dvfs_freq_table. */
int acpm_build_mif_fvmap(const ect_image_view_t *ect, const asv_fuses_t *fuses, int usb_boot, uint8_t *arena, uint32_t arena_size, uint32_t *used_size);
int acpm_apply_usb_mif_limits(const ect_image_view_t *ect, uint8_t *storage);
int acpm_build_mif_dvfs_table(const ect_image_view_t *ect, const asv_fuses_t *fuses, int usb_boot, mif_dvfs_table_t *table);
