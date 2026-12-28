#include <arch/mmio.h>
#include <drivers/uart/uart.h>
#include <drivers/uart/uart_regs.h>

void uart_init(uint32_t input_clock_hz, uint32_t baud_rate)
{
	uint32_t divisor;
	uint32_t value;

	if (baud_rate == 0)
		return;
	divisor = input_clock_hz / (UART_OVERSAMPLING * baud_rate) - 1;

	value = readl(UART_BASE + UART_USI_CON);
	writel(value & ~USI_CON_RESET, UART_BASE + UART_USI_CON);

	writel(ULCON_CS8, UART_BASE + UART_ULCON);
	writel(UCON_TIMEOUT(3) | UCON_TXMODE_CPU | UCON_RXMODE_CPU, UART_BASE + UART_UCON);
	writel(UFCON_FIFOMODE, UART_BASE + UART_UFCON);
	writel(0, UART_BASE + UART_UMCON);
	writel(UTRSTAT_TXE | UTRSTAT_TXFE, UART_BASE + UART_UTRSTAT);

	value = readl(UART_BASE + UART_UBRDIV);
	writel((value & ~UBRDIV_MASK) | (divisor & UBRDIV_MASK), UART_BASE + UART_UBRDIV);

	value = readl(UART_BASE + UART_UFRACVAL);
	writel(value & ~UFRACVAL_MASK, UART_BASE + UART_UFRACVAL);

	writel(UINTM_MASK_ALL, UART_BASE + UART_UINTM);
}

void uart_putc(char value)
{
	while ((readl(UART_BASE + UART_UTRSTAT) & UTRSTAT_TXFE) == 0)
		;
	writel((uint32_t)value, UART_BASE + UART_UTXH);
}

void uart_puts(const char *text)
{
	while (*text != '\0') {
		if (*text == '\n')
			uart_putc('\r');
		uart_putc(*text);
		++text;
	}
}
