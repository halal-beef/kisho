#include <drivers/acpm/acpm_layout.h>
#include <drivers/acpm/acpm_mailbox.h>
#include <drivers/acpm/acpm_mailbox_regs.h>
#include <drivers/acpm/dvfs.h>
#include <arch/mmio.h>

static acpm_runtime_t g_mailbox_runtime;

const acpm_runtime_t *acpm_runtime(void)
{
	return &g_mailbox_runtime;
}

void acpm_set_parameter_window(uintptr_t base, uintptr_t end)
{
	g_mailbox_runtime.parameter_base = base;
	g_mailbox_runtime.parameter_end = end;
}

int acpm_init_mailbox(void)
{
	volatile acpm_framework_prefix_t *framework = (volatile acpm_framework_prefix_t *)ACPM_FRAMEWORK_HEADER_BASE;
	volatile acpm_ipc_channel_t *channels;
	volatile acpm_ipc_channel_t *channel;
	uint32_t channel_offset = framework->ipc_channels;

	if (channel_offset == 0 || channel_offset >= ACPM_PARAMETER_WINDOW)
		return -1;

	channels = (volatile acpm_ipc_channel_t *)(uintptr_t)(APM_SRAM_BASE + channel_offset);
	channel = &channels[ACPM_CHANNEL_ID];

	if (channel->ch.rx_base == 0 || channel->ch.tx_base == 0 || channel->ch.q_len == 0 || channel->ch.q_elem_size == 0)
		return -1;

	g_mailbox_runtime.tx_base = APM_SRAM_BASE + channel->ch.rx_base;
	g_mailbox_runtime.rx_base = APM_SRAM_BASE + channel->ch.tx_base;
	g_mailbox_runtime.mailbox_base = ACPM_INTGR0 - 0x8;
	g_mailbox_runtime.channel_id = ACPM_CHANNEL_ID;
	g_mailbox_runtime.queue_length = channel->ch.q_len;
	g_mailbox_runtime.element_size = channel->ch.q_elem_size;
	return 0;
}

void acpm_publish_status(uint32_t status)
{
	writel(status, ACPM_AP_ISSR3);
	writel(1 << (ACPM_CHANNEL_ID + 16), ACPM_INTGR0);
}

int acpm_mif_set_frequency(uint32_t level, int change_voltage)
{
	const acpm_runtime_t *runtime = &g_mailbox_runtime;
	const fvmap_header_t *header = (void *)runtime->parameter_base;
	volatile uint32_t *tx_front;
	volatile uint32_t *rx_rear;
	volatile uint32_t *command;
	volatile uint8_t *control;
	uint32_t offset;
	uint32_t front;

	if (header == 0 || runtime->parameter_end < runtime->parameter_base || runtime->parameter_end - runtime->parameter_base < sizeof(*header) || runtime->tx_base < 8 || runtime->rx_base < 8 || ((runtime->tx_base | runtime->rx_base) & 3) != 0 || runtime->queue_length == 0 || runtime->element_size < 16 || (runtime->element_size & 3) != 0 || level >= header->num_of_lv)
			return -1;

	offset = header->o_ratevolt + level * 8;

	if ((uint64_t)offset + 8 > runtime->parameter_end - runtime->parameter_base)
		return -1;

	tx_front = (void *)(runtime->tx_base - 4);
	rx_rear = (void *)(runtime->rx_base - 8);
	front = *tx_front;

	if (front >= runtime->queue_length || *rx_rear >= runtime->queue_length)
		return -1;

	control = (void *)runtime->parameter_end;

	if (change_voltage == 0)
		control[0x19] = 0x5a;

	command = (void *)(runtime->tx_base + front * runtime->element_size);
	command[0] = 0;
	command[1] = readl(runtime->parameter_base + offset);
	command[2] = 6;
	command[3] = 6;

	*tx_front = (front + 1) % runtime->queue_length;

	writel(0xffff, runtime->mailbox_base + 0x20);
	writel(1 << ((runtime->channel_id + 16) & 31), runtime->mailbox_base + 8);

	for (;;) {
		while ((readl(runtime->mailbox_base + 0x28) & 15) == 0)
			;

		command = (void *)(runtime->rx_base + *rx_rear * runtime->element_size);
		if (command[0] == 0)
			break;
	}

	*rx_rear = (*rx_rear + 1) % runtime->queue_length;

	writel(2, runtime->mailbox_base + 0x20);

	control[0x19] = 0;

	writel(0, control + 0x14);
	return 0;
}
