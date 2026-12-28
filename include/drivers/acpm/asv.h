#pragma once

#include <stddef.h>
#include <stdint.h>

#define ASV_TABLE_BASE    		 0x10009000

#define ASV_GROUP0 	      		 (ASV_TABLE_BASE + 0x00)
#define ASV_GROUP1 	      		 (ASV_TABLE_BASE + 0x04)
#define ASV_GROUP2 	      		 (ASV_TABLE_BASE + 0x08)

#define ASV_TABLE_VERSION 		 (ASV_TABLE_BASE + 0x0c)
#define ASV_VMIN(i)       		 (ASV_TABLE_BASE + 0x10 + (i) * 4)
#define ASV_VOLTAGE(i)    		 (ASV_TABLE_BASE + 0x20 + (i) * 4)

#define ASV_FUSED_VMIN_WORDS     4
#define ASV_PACKED_VOLTAGE_WORDS 8

typedef struct {
	uint32_t voltage_group;
	uint32_t fused_vmin[ASV_FUSED_VMIN_WORDS];
	uint32_t packed_voltage[ASV_PACKED_VOLTAGE_WORDS];
	uint32_t domain_group_fuse0;
	uint32_t domain_group_fuse2;
	uint32_t chipid_unique_low;
	uint32_t chipid_unique_high;
} asv_fuses_t;

/* Reads and caches the exact fuse words consumed by the stock DVFS builder. */
int acpm_asv_read_fuses(asv_fuses_t *fuses);
int acpm_asv_table_value(const asv_fuses_t *fuses, uint32_t group_index, uint32_t field_index, int32_t *value);
