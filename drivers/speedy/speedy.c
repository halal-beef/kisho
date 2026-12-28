#include <arch/mmio.h>
#include <drivers/speedy/speedy.h>
#include <drivers/speedy/speedy_regs.h>

static void speedy_fifo_reset(uintptr_t base)
{
	setbits_32(base + SPEEDY_FIFO_CTRL_OFFSET, SPEEDY_FIFO_RESET);
	while ((readl(base + SPEEDY_FIFO_STATUS_OFFSET) & SPEEDY_FIFO_EMPTY) == 0)
		;
}

static int speedy_wait_transfer(uintptr_t base)
{
	uint32_t remaining = 1000;
	int result = -1;

	while (remaining-- != 0) {
		if ((readl(base + SPEEDY_INT_STATUS_OFFSET) & SPEEDY_TRANSFER_DONE) != 0) {
			result = 0;
			break;
		}
	}

	writel(0xffffffff, base + SPEEDY_INT_STATUS_OFFSET);
	return result;
}

int speedy_init(uintptr_t base)
{
	uint32_t control;

	writel(0xffffffff, base + SPEEDY_INT_STATUS_OFFSET);

	control = readl(base + SPEEDY_CTRL_OFFSET);
	writel(control | SPEEDY_CTRL_SW_RESET, base + SPEEDY_CTRL_OFFSET);
	while ((readl(base + SPEEDY_CTRL_OFFSET) & SPEEDY_CTRL_SW_RESET) != 0);

	setbits_32(base + SPEEDY_CTRL_OFFSET, SPEEDY_CTRL_ENABLE);
	return 0;
}

static void speedy_prepare_transaction(uintptr_t base, uint32_t interrupt_mask, uint32_t command)
{
	speedy_fifo_reset(base);
	setbits_32(base + SPEEDY_FIFO_CTRL_OFFSET, SPEEDY_FIFO_SINGLE_TRIGGER);
	writel(0xffffffff, base + SPEEDY_INT_STATUS_OFFSET);
	writel(interrupt_mask, base + SPEEDY_INT_ENABLE_OFFSET);
	writel(command, base + SPEEDY_COMMAND_OFFSET);
}

int speedy_read(uintptr_t base, uint32_t slave, uint8_t register_address, uint8_t *value_out)
{
	uint32_t address;
	int result;

	if (value_out == 0)
		return -1;

	address = (uint32_t)register_address + ((slave & 0xf) << 8);
	speedy_prepare_transaction(base, SPEEDY_INT_READ_MASK, (address << SPEEDY_ADDRESS_SHIFT) | SPEEDY_ACCESS_RANDOM);

	result = speedy_wait_transfer(base);

	if (result == 0)
		*value_out = (uint8_t)readl(base + SPEEDY_RX_DATA_OFFSET);
	return result;
}

int speedy_write(uintptr_t base, uint32_t slave, uint8_t register_address, uint8_t value)
{
	uint32_t address = (uint32_t)register_address + ((slave & 0xf) << 8);
	int result;

	speedy_prepare_transaction(base, SPEEDY_INT_WRITE_MASK, (address << SPEEDY_ADDRESS_SHIFT) | SPEEDY_ACCESS_RANDOM | SPEEDY_DIRECTION_WRITE);
	writel(value, base + SPEEDY_TX_DATA_OFFSET);
	result = speedy_wait_transfer(base);
	return result;
}
