#pragma once

#include <stddef.h>
#include <stdint.h>

#define ECT_MAX_TIMING_MODULES 14
#define ECT_NEWTIME_LINKER_KEY ((uint64_t)0x11111111)

typedef struct {
	const uint8_t *image;
	uint32_t image_size;
	uint32_t revision;
} ect_image_view_t;

typedef struct {
	uint32_t para;
	uint32_t version;
	uint32_t image_size;
	uint32_t header_count;
} ect_header_t;

int ect_materialize_native(const ect_image_view_t *view, uint8_t *storage, uint64_t runtime_address, uint32_t *used);

typedef struct {
	const uint8_t *name;
	uint32_t name_length;
	uint32_t offset;
	uint32_t size;
} ect_section_t;

typedef struct {
	const uint8_t *base;
	uint32_t size;
	uint32_t format_version;
	uint32_t version_code;
	uint32_t entry_count;
} ect_newtime_block_t;

typedef struct {
	uint64_t key;
	uint32_t num_of_level;
	uint32_t num_of_timing_param;
	uint32_t auxiliary_count;
	const uint8_t *timing_parameter;
} ect_timing_entry_t;

typedef struct {
	const uint8_t *base;
	uint32_t size;
	uint32_t parser_version;
	uint32_t version_code;
	uint32_t entry_count;
} ect_table_block_t;

typedef struct {
	const uint8_t *name;
	uint32_t name_length;
	uint32_t offset;
	const uint8_t *data;
	uint32_t size;
} ect_table_entry_t;

typedef struct {
	uint32_t type;
	uint32_t num_of_frequency;
	const uint8_t *frequency_list;
	uint32_t size;
} ect_pll_view_t;

typedef struct {
	uint32_t frequency;
	uint32_t p;
	uint32_t m;
	uint32_t s;
	uint32_t k;
} ect_pll_frequency_t;

typedef struct {
	uint32_t max_frequency;
	uint32_t min_frequency;
	int32_t boot_level_idx;
	int32_t resume_level_idx;
	uint32_t mode;
	uint32_t num_of_clock;
	uint32_t num_of_level;
	const uint8_t *clock_data;
	const uint8_t *clock_sfrs;
	const uint8_t *levels;
	const uint8_t *values;
	uint32_t size;
} ect_dvfs_domain_view_t;

typedef struct {
	uint32_t level;
	int32_t enabled;
} ect_dvfs_level_t;

typedef struct {
	uint32_t version;
	int32_t boot_level_idx;
	int32_t resume_level_idx;
	const uint8_t *level_enable;
	const uint8_t *compact_values;
	const uint8_t *full_values;
	uint32_t voltage_step;
	uint32_t size;
} ect_voltage_table_view_t;

typedef struct {
	uint32_t num_of_group;
	uint32_t num_of_level;
	uint32_t num_of_table;
	uint32_t parser_version;
	const uint8_t *levels;
	const uint8_t *tables;
	uint32_t size;
} ect_voltage_domain_view_t;

typedef struct {
	uint32_t num_of_col;
	uint32_t num_of_row;
	const uint8_t *parameters;
	uint32_t size;
} ect_gen_table_view_t;

typedef struct {
	uint32_t num_of_group;
	uint32_t num_of_level;
	const uint8_t *values;
	uint32_t voltage_step;
	uint32_t size;
} ect_margin_domain_view_t;

typedef struct {
	uint64_t key;
	ect_timing_entry_t entry;
} ect_timing_module_t;

typedef struct {
	uint64_t link_key;
	uint32_t level;
	uint32_t level_count;
	uint32_t module_count;
	ect_timing_module_t module[ECT_MAX_TIMING_MODULES];
} ect_timing_set_t;

int ect_open_embedded(ect_image_view_t *view);
int ect_apply_boot_selection(ect_image_view_t *view, const uint8_t *test_header);
int ect_publish_after_dram_init(const ect_image_view_t *view);
int ect_parse_header(const ect_image_view_t *view, ect_header_t *header);
int ect_find_section(const ect_image_view_t *view, const char *name, ect_section_t *section);
int ect_open_table_block(const ect_image_view_t *view, const ect_section_t *section, ect_table_block_t *block);
int ect_table_find_entry(const ect_table_block_t *block, const char *name, ect_table_entry_t *entry);
int ect_open_dvfs_domain(const ect_table_block_t *block, const ect_table_entry_t *entry, ect_dvfs_domain_view_t *domain);
int ect_dvfs_domain_read_level(const ect_dvfs_domain_view_t *domain, uint32_t index, ect_dvfs_level_t *level);
int ect_dvfs_domain_read_sfr(const ect_dvfs_domain_view_t *domain, uint32_t index, uint32_t *address);
int ect_dvfs_domain_read_value(const ect_dvfs_domain_view_t *domain, uint32_t level, uint32_t clock, uint32_t *value);
int ect_open_pll(const ect_table_block_t *block, const ect_table_entry_t *entry, ect_pll_view_t *pll);
int ect_pll_read_frequency(const ect_pll_view_t *pll, uint32_t index, ect_pll_frequency_t *frequency);
int ect_open_voltage_domain(const ect_table_block_t *block, const ect_table_entry_t *entry, ect_voltage_domain_view_t *domain);
int ect_voltage_domain_find_table(const ect_voltage_domain_view_t *domain, uint32_t table_version, ect_voltage_table_view_t *table);
int ect_voltage_table_read_value(const ect_voltage_domain_view_t *domain, const ect_voltage_table_view_t *table, uint32_t group, uint32_t level, int32_t *value);
int ect_open_margin_domain(const ect_table_block_t *block, const ect_table_entry_t *entry, ect_margin_domain_view_t *domain);
int ect_margin_domain_read_value(const ect_margin_domain_view_t *domain, uint32_t group, uint32_t level, uint32_t *value);
int ect_open_gen_table(const ect_table_block_t *block, const ect_table_entry_t *entry, ect_gen_table_view_t *table);
int ect_gen_table_read_value(const ect_gen_table_view_t *table, uint32_t row, uint32_t column, uint32_t *value);

int ect_open_newtime(const ect_image_view_t *view, const ect_section_t *section, ect_newtime_block_t *block);
int ect_newtime_find_key(const ect_newtime_block_t *block, uint64_t key, ect_timing_entry_t *entry);
int ect_timing_entry_read32(const ect_timing_entry_t *entry, uint32_t level, uint32_t parameter, uint32_t *value);
int ect_timing_entry_read_flat32(const ect_timing_entry_t *entry, uint32_t index, uint32_t *value);
int ect_timing_entry_read64(const ect_timing_entry_t *entry, uint32_t level, uint32_t parameter, uint64_t *value);
int ect_resolve_timing_set(const ect_newtime_block_t *block, uint64_t link_key, ect_timing_set_t *set);
