#include <drivers/gpio/gpio.h>
#include <drivers/gpio/gpio_regs.h>
#include <arch/mmio.h>

void gpio_configure_power_key(void)
{
	/* Disable the internal pull on GPA2-4 without changing its mux. */
	clrbits_32(GPA2_PUD, GPIO_FIELD_MASK(4));
}

void gpio_configure_uart(void)
{
	uint32_t value = readl(GPP4_CON);

	/* Route USI_PERIC0_UART_DBG to GPP4-6 and GPP4-7. */
	value &= ~(GPIO_FIELD_MASK(6) | GPIO_FIELD_MASK(7));
	value |= GPIO_FIELD(6, GPP4_FUNC_UART_DBG) |
		 GPIO_FIELD(7, GPP4_FUNC_UART_DBG);
	writel(value, GPP4_CON);
}
