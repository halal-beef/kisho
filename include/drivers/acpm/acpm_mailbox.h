#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct {
	uint32_t front;
	uint32_t rear;
	uint32_t length;
	uint32_t element_size;
} acpm_queue_t;

typedef struct {
	uint32_t plugins;
	uint32_t num_plugins;
	uint32_t ipc_channels;
	uint32_t num_ipc_channels;
	uint32_t pid_framework;
	uint32_t pid_max;
	uint32_t ipc_ap_max;
	uint32_t ipc_cp_max;
	uint32_t ipc_gnss_max;
	uint32_t ipc_wlbt_max;
	uint32_t ipc_max;
	uint32_t irq_max;
	uint32_t ktime_index;
	uint32_t log_buf_rear;
	uint32_t log_buf_front;
	uint32_t log_data;
	uint32_t log_entry_size;
	uint32_t log_entry_len;
	uint32_t ipc_base;
	uint32_t ipc_buf_tx_size;
	uint32_t total_size;
	uint32_t fw_size;
	uint32_t intr_to_skip;
	uint32_t intr_flag_offset;
} acpm_framework_prefix_t;

typedef struct {
	uint32_t rx_rear;
	uint32_t rx_front;
	uint32_t rx_base;
	uint32_t rx_indr_buf;
	uint32_t rx_indr_buf_base;
	uint32_t rx_indr_buf_size;
	uint32_t tx_rear;
	uint32_t tx_front;
	uint32_t tx_base;
	uint32_t q_len;
	uint32_t q_elem_size;
	uint32_t credit;
	uint32_t mbox_addr;
} acpm_channel_info_t;

typedef struct {
	uint32_t id;
	uint32_t field;
	int32_t owner;
	uint32_t type;
	acpm_channel_info_t ch;
	uint32_t ap_poll;
} acpm_ipc_channel_t;

typedef struct {
	uintptr_t tx_base;
	uintptr_t rx_base;
	uintptr_t mailbox_base;
	uintptr_t parameter_base;
	uintptr_t parameter_end;
	uint32_t channel_id;
	uint32_t queue_length;
	uint32_t element_size;
} acpm_runtime_t;

int acpm_init_mailbox(void);
int acpm_mif_set_frequency(uint32_t level, int change_voltage);
const acpm_runtime_t *acpm_runtime(void);
void acpm_set_parameter_window(uintptr_t base, uintptr_t end);
void acpm_publish_status(uint32_t status);
