#include <drivers/chipid/chipid.h>
#include <arch/arch.h>
#include <boot/boot.h>
#include <drivers/dmc/dmc_diagnostics.h>
#include <drivers/dmc/dmc_dram.h>
#include <drivers/dmc/dmc_layout.h>
#include <drivers/dmc/dmc_log.h>
#include <drivers/dmc/dmc_mc_regs.h>
#include <drivers/dmc/dmc_phy_regs.h>
#include <drivers/dmc/dmc_poll.h>
#include <drivers/mct/mct.h>
#include <core/memory.h>
#include <arch/mmio.h>
#include <arch/smc.h>
#include <drivers/uart/uart.h>

volatile uint8_t g_dmc_debug_control;

static void format_number(uint32_t number, uint32_t radix, uint32_t width, char *buffer)
{
	static const char digits[] = "0123456789ABCDEF";

	buffer[width] = 0;

	while (width != 0) {
		buffer[--width] = digits[number % radix];
		number /= radix;
	}
}

static void print_number(uint32_t number, uint32_t radix, uint32_t width)
{
	char buffer[9];

	format_number(number, radix, width, buffer);
	uart_puts(buffer);
}

static void usb_flush(dmc_diagnostics_t *diagnostics)
{
	smc_call(0x82000301, (uintptr_t)diagnostics->usb_buffer, diagnostics->usb_used, 0, 0);
	diagnostics->usb_used = 0;
}

static void usb_append(dmc_diagnostics_t *diagnostics, const void *data, uint8_t length)
{
	if (diagnostics->usb_used > 0xf0)
		usb_flush(diagnostics);

	memcpy(diagnostics->usb_buffer + diagnostics->usb_used, data, length);
	diagnostics->usb_used = (uint8_t)(diagnostics->usb_used + length);
}

static const char *dmc_lpddr5_manufacturer(uint8_t id)
{
	switch (id) {
	case 0x01:
		return "Samsung";
	case 0x04:
		return "Etron";
	case 0x05:
		return "Nanya";
	case 0x06:
		return "SK hynix";
	case 0x08:
		return "Winbond";
	case 0x09:
		return "ESMT";
	case 0x13:
		return "CXMT";
	case 0x8f:
		return "CXSH";
	case 0x9b:
		return "YMTC";
	case 0x9c:
		return "Shenzhen Wodposit Electronics";
	case 0xcd:
		return "Piecemakers Technology";
	case 0xe5:
		return "Dosilicon";
	case 0xec:
		return "Wuhan Sifang Chuangxin Technology";
	case 0xff:
		return "Micron";
	default:
		return "Unknown";
	}
}

#define USB_REPORT_LIMIT 248

static void usb_text(dmc_diagnostics_t *diagnostics, const char *text)
{
	while (*text != 0) {
		if (diagnostics->usb_used == USB_REPORT_LIMIT)
			usb_flush(diagnostics);

		diagnostics->usb_buffer[diagnostics->usb_used++] = (uint8_t)*text++;
	}
}

void dmc_usb_dram_report(dmc_diagnostics_t *diagnostics, const dmc_dram_info_t *info, uint64_t size_bytes)
{
	uint32_t mib = (uint32_t)(size_bytes >> 20);
	char number[11];
	uint8_t ids[8];
	uint32_t count = 0;
	uint32_t i;

	/* MR5 zero marks an absent rank. Report each populated vendor once. */
	for (uint32_t channel = 0; channel < 4; ++channel) {
		for (uint32_t rank = 0; rank < 2; ++rank) {
			uint8_t id = info->mr5[channel][rank];

			if (id == 0)
				continue;

			for (i = 0; i < count && ids[i] != id; ++i)
				;

			if (i == count)
				ids[count++] = id;
		}
	}

	diagnostics->usb_used = 0;
	usb_text(diagnostics, "[Kisho] DRAM Information\n[Kisho] Type: LPDDR5\n" "[Kisho] Capacity: ");
	format_number(mib, 10, 10, number);

	for (i = 0; i < 9 && number[i] == '0'; ++i)
		;

	usb_text(diagnostics, number + i);
	usb_text(diagnostics, " MiB\n[Kisho] Manufacturer: ");

	if (count == 0)
		usb_text(diagnostics, "Unknown");

	for (i = 0; i < count; ++i) {
		/* Keep each name and MR5 together in one Hubble response. */
		if (diagnostics->usb_used + 64 > USB_REPORT_LIMIT) {
			usb_flush(diagnostics);
			usb_text(diagnostics, "[Kisho] Manufacturer: ");
		} else if (i != 0) {
			usb_text(diagnostics, ", ");
		}

		usb_text(diagnostics, dmc_lpddr5_manufacturer(ids[i]));
		usb_text(diagnostics, " (MR5=0x");
		format_number(ids[i], 16, 2, number);
		usb_text(diagnostics, number);
		usb_text(diagnostics, ")");
	}

	usb_flush(diagnostics);
}

static uint32_t read_word(uintptr_t address)
{
	return readl(address);
}

static void dump(dmc_diagnostics_t *diagnostics, uint32_t usb, uint32_t kind, uint32_t channels)
{
	uintptr_t base;
	uint32_t size;
	char marker[] = "DUMP1000";
	char buffer[9];
	uint32_t channel;
	uint32_t offset;

	if (kind == 2) {
		base = DMC_CONTEXT_BASE;
		size = 0x1a0;
	} else if (kind == 0) {
		base = DMC_MC_CH0_BASE;
		size = 0x500;
		marker[4] = '2';
	} else if (kind == 1) {
		base = DMC_PHY_CH0_BASE;
		size = 0xe00;
		marker[4] = '3';
	} else if (kind == 4) {
		base = DMC_PHY_TRAINING_BASE;
		size = DMC_PHY_TRAINING_SIZE;
		marker[4] = '5';
	} else {
		return;
	}

	for (channel = 0; channel < channels; ++channel) {
		uintptr_t address = base + channel * (kind == 4 ? DMC_PHY_TRAINING_SIZE : 0x100000);

		marker[7] = (char)('0' + channel);

		if (usb != 0)
			usb_append(diagnostics, marker, 8);
		else
			uart_puts(marker);

		for (offset = 0; offset < size; offset += 4) {
			format_number(read_word(address + offset), 16, 8, buffer);

			if (usb != 0)
				usb_append(diagnostics, buffer, 8);
			else
				uart_puts(buffer);
		}

		if (usb != 0)
			usb_append(diagnostics, "YYYYYYYY", 8);
		else
			uart_puts("YYYYYYYY");
	}
}

static void print_context(void)
{
	uint32_t offset;

	uart_puts("\n          |          0x0|          0x4|          0x8|          0xC|\n");
	uart_puts("-------------------------------------------------------------------\n");

	for (offset = 0; offset < 0x1a0; offset += 4) {
		if ((offset & 15) == 0) {
			if (offset != 0)
				uart_puts("\n");

			uart_puts("  ");
			print_number(DMC_CONTEXT_BASE + offset, 16, 8);
			uart_puts("|");
		}

		uart_puts("     ");
		print_number(read_word(DMC_CONTEXT_BASE + offset), 16, 8);
		uart_puts("|");
	}

	uart_puts("\n");
}

static void print_training_log(const dmc_training_log_t *log)
{
	uint32_t index;

	uart_puts("\n loc -> ");

	if (log->cursor == 0xff)
		uart_puts("0");
	else
		print_number(log->cursor, 10, 2);

	uart_puts("\n");

	for (index = 0; index < 20; ++index) {
		const dmc_training_log_entry_t *entry = &log->entry[index];

		uart_puts("  [");
		print_number(index, 10, 2);
		uart_puts("]  ");
		print_number(entry->type, 10, 1);
		uart_puts("  ");
		print_number(entry->frequency, 10, 4);
		uart_puts("  ");
		print_number(entry->channel, 10, 1);
		uart_puts("  ");
		print_number(entry->detail, 10, 1);
		uart_puts("  ");
		print_number(entry->sample0, 10, 3);
		uart_puts("  0x");
		print_number(entry->fail0[0], 16, 4);
		uart_puts("  0x");
		print_number(entry->fail0[1], 16, 4);
		uart_puts("  ");
		print_number(entry->sample1, 10, 3);
		uart_puts("  0x");
		print_number(entry->fail1[0], 16, 4);
		uart_puts("  0x");
		print_number(entry->fail1[1], 16, 4);
		uart_puts("  ");
		print_number(entry->boot_step, 10, 2);
		uart_puts("\n");
	}

	uart_puts("\n");
}

static void bulk_log(dmc_diagnostics_t *diagnostics)
{
	uint32_t product = chipid_product_id();
	uint32_t channel;
	uint32_t channels = 0;
	uint32_t selector;
	char buffer[9];
	volatile uint32_t *markers = (void *)(uintptr_t)(DMC_CONTEXT_BASE + 0xd0);
	volatile uint32_t *error = (void *)(uintptr_t)(DMC_CONTEXT_BASE + 0x24);

	diagnostics->usb_used = 0;

	for (channel = 0; channel < 4; ++channel)
		if (markers[channel] != 0)
			++channels;

	selector = boot_get_second_boot_selector();

	if (((selector >> ((selector & 7) << 2)) & 0xf) == 4) {
		usb_append(diagnostics, "UUUUUUUUV0010000", 16);
		format_number(product, 16, 8, buffer);
		usb_append(diagnostics, buffer, 8);
		usb_append(diagnostics, "D", 1);
		format_number(*error, 16, 7, buffer);
		usb_append(diagnostics, buffer, 7);
		dump(diagnostics, 1, 2, 1);
		usb_append(diagnostics, "ZZZZZZZZ", 8);
		usb_flush(diagnostics);
	}

	g_dmc_debug_control = 0;

	while (g_dmc_debug_control == 0) {
		mct_udelay(10000000);
		uart_puts("\nUUUUUUUUV0010000");
		print_number(product, 16, 8);
		uart_puts("D");
		print_number(*error, 16, 7);
		dump(diagnostics, 0, 2, 1);
		dump(diagnostics, 0, 0, 1);
		dump(diagnostics, 0, 1, 4);
		dump(diagnostics, 0, 4, channels);
		uart_puts("ZZZZZZZZ\n");
	}
}

void dmc_error_halt(uint32_t error_code, dmc_diagnostics_t *diagnostics)
{
	volatile uint32_t *error = (void *)(uintptr_t)(DMC_CONTEXT_BASE + 0x24);

	if (diagnostics->uart_available != 0) {
		print_training_log(diagnostics->log);
		*error |= 1 << (error_code & 31);
		uart_puts("\nDMC ");
		print_number(error_code, 10, 3);
		print_context();
		bulk_log(diagnostics);
		uart_puts("\nREADY TO DEBUG! \n");
	}

	arch_wait_for_interrupt();
}

void dmc_poll_timeout(const dmc_poll_failure_t *failure, void *context)
{
	dmc_diagnostics_t *diagnostics = context;
	uint32_t bits = 0;
	uint32_t mask = failure->request->mask;

	dmc_training_log_add(diagnostics->log, 2, (uint8_t)failure->channel, failure->detail, readl(DMC_CONTEXT_BASE + 0x48), readl(DMC_CONTEXT_BASE + 0x90));

	if (diagnostics->uart_available != 0) {
		uart_puts("\n[error] ch: ");
		print_number(failure->channel, 10, 1);
		uart_puts(", addr: 0x");
		print_number((uint32_t)failure->address, 16, 8);
		uart_puts("[");

		while (mask != 0) {
			++bits;
			mask >>= 1;
		}

		print_number(bits + failure->request->shift - 1, 10, 2);
		uart_puts(":");
		print_number(failure->request->shift, 10, 2);
		uart_puts("], SFR: 0x");
		print_number(failure->sample, 16, 8);
		uart_puts(", expect: 0x");
		print_number(failure->expected, 16, 8);
		uart_puts(", read: 0x");
		print_number(failure->observed, 16, 8);
		uart_puts("\n file: ");
		uart_puts(failure->request->file);
		uart_puts("\n function: ");
		uart_puts(failure->request->function);
		uart_puts("\n line: ");
		print_number(failure->request->line, 10, 8);
		uart_puts("\n");
	}

	dmc_error_halt(failure->request->failure_code, diagnostics);
}
