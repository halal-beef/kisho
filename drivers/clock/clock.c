#include <drivers/chipid/chipid.h>
#include <drivers/clock/clock.h>
#include <drivers/clock/clock_blocks.h>
#include <drivers/clock/clock_regs.h>
#include <drivers/acpm/dvfs.h>
#include <arch/mmio.h>
#include <stddef.h>
#include <stdint.h>

static const uint16_t cmu_cmgp_div_table[11] = { 0x000d, 0x0000, 0x0001, 0x0001,
						 0x0001, 0x0001, 0x0001, 0x0000,
						 0x0000, 0x0000, 0x0000 };

static const uint8_t cmu_cmgp_mux_table[11] = { 0x01, 0x01, 0x01, 0x01,
						0x01, 0x01, 0x01, 0x01,
						0x01, 0x01, 0x01 };

static const uint16_t cmu_csis_div_table[1] = { 0x0001 };
static const uint16_t cmu_dns_div_table[1] = { 0x0001 };
static const uint16_t cmu_dpu_div_table[1] = { 0x0002 };
static const uint16_t cmu_dsp_div_table[1] = { 0x0001 };
static const uint16_t cmu_dsp1_div_table[1] = { 0x0001 };
static const uint16_t cmu_dsp2_div_table[1] = { 0x0001 };
static const uint16_t cmu_dnc_div_table[1] = { 0x0003 };
static const uint16_t cmu_g2d_div_table[1] = { 0x0001 };
static const uint16_t cmu_ipp_div_table[1] = { 0x0001 };
static const uint16_t cmu_itp_div_table[1] = { 0x0001 };
static const uint16_t cmu_mcsc_div_table[1] = { 0x0001 };
static const uint16_t cmu_mfc0_div_table[1] = { 0x0003 };
static const uint16_t cmu_npuc_div_table[2] = { 0x0000, 0x0003 };
static const uint16_t cmu_npu_div_table[1] = { 0x0003 };
static const uint16_t cmu_npu10_div_table[2] = { 0x0000, 0x0003 };
static const uint16_t cmu_npu11_div_table[1] = { 0x0003 };
static const uint16_t cmu_ssp_div_table[1] = { 0x0001 };
static const uint16_t cmu_tnr_div_table[1] = { 0x0001 };
static const uint16_t cmu_vra_div_table[1] = { 0x0001 };
static const uint16_t cmu_vts_div_table[8] = { 0x0000, 0x0000, 0x0001, 0x0001,
					       0x0000, 0x0001, 0x0001, 0x0001 };
static const uint8_t cmu_vts_mux_table[4] = { 0x01, 0x00, 0x00, 0x00 };
static const uint16_t cmu_peric0_div_table[11] = { 0x0002, 0x0000, 0x0000,
						   0x0000, 0x0000, 0x0000,
						   0x0000, 0x0000, 0x0000,
						   0x0000, 0x0001 };
static const uint16_t cmu_peric1_div_table[12] = { 0x0001, 0x0000, 0x0000,
						   0x0000, 0x0000, 0x0000,
						   0x0000, 0x0000, 0x0000,
						   0x0000, 0x0000, 0x0001 };

static void cmu_write_div_table(uintptr_t base, const uint16_t *table, uint32_t count)
{
	uint32_t index;

	for (index = 0; index < count; ++index) {
		if (table[index] != 0xffff)
			writel(table[index], base + 0x1800 + index * 4);
	}
}

static void cmu_write_mux_table(uintptr_t base, const uint8_t *table, uint32_t count)
{
	uint32_t index;

	for (index = 0; index < count; ++index) {
		if (table[index] != 0xff)
			writel(table[index], base + 0x1000 + index * 4);
	}
}

static const uintptr_t cmu_user_muxes[] = {
	CMU_CORE_BASE + PLL_CON0_MUX_CLKCMU_CORE_BUS_USER,
	CMU_APM_BASE + PLL_CON0_MUX_CLKCMU_APM_BUS_USER,
	CMU_BUS0_BASE + PLL_CON0_MUX_CLKCMU_BUS0_BUS_USER,
	CMU_BUS1_BASE + PLL_CON0_MUX_CLKCMU_BUS1_BUS_USER,
	CMU_BUS1_BASE + PLL_CON0_MUX_CLKCMU_BUS1_SSS_USER,
	CMU_HSI0_BASE + PLL_CON0_MUX_CLKCMU_HSI0_BUS_USER,
	CMU_HSI0_BASE + PLL_CON0_MUX_CLKCMU_HSI0_USB31DRD_USER,
	CMU_HSI1_BASE + PLL_CON0_MUX_CLKCMU_HSI1_BUS_USER,
	CMU_HSI1_BASE + PLL_CON0_MUX_CLKCMU_HSI1_MMC_CARD_USER,
	CMU_HSI1_BASE + PLL_CON0_MUX_CLKCMU_HSI1_UFS_CARD_USER,
	CMU_HSI1_BASE + PLL_CON0_MUX_CLKCMU_HSI1_UFS_EMBD_USER,
	CMU_PERIC0_BASE + PLL_CON0_MUX_CLKCMU_PERIC0_BUS_USER,
	CMU_PERIC1_BASE + PLL_CON0_MUX_CLKCMU_PERIC1_BUS_USER,
	CMU_PERIC1_BASE + PLL_CON0_MUX_CLKCMU_PERIC1_USI09_USI_USER,
	CMU_PERIC1_BASE + PLL_CON0_MUX_CLKCMU_PERIC1_USI_I2C_USER
};

void clock_prepare_pre_dmc(void)
{
	uint32_t index;

	for (index = 0; index < sizeof(cmu_user_muxes) / sizeof(cmu_user_muxes[0]); ++index)
		clrbits_32(cmu_user_muxes[index], PLL_MUX_SEL);
}

static void pll_wait_stable(uintptr_t con3)
{
	while (!(readl(con3) & PLL_STABLE))
		;
}

static void clock_mmc_pll_init(void)
{
	clrsetbits_32(CMU_TOP_PLL_MMC_CON1, PLL_MODE_MASK, PLL_MANUAL_MODE);
	if (readl(CMU_TOP_PLL_MMC_CON3) & PLL_ENABLE)
		pll_wait_stable(CMU_TOP_PLL_MMC_CON3);

	clrbits_32(CMU_TOP_PLL_MMC_CON0, PLL_MUX_SEL);
	writel(150, CMU_TOP_PLL_MMC_LOCKTIME);
	/* Stock BL2 uses K = -15124. The kernel's 808 MHz entry uses +5041. */
	clrsetbits_32(CMU_TOP_PLL_MMC_CON5, PLL_K_MASK, PLL_K(-15124));
	writel(PLL_ENABLE | PLL_MPS(31, 1, 0), CMU_TOP_PLL_MMC_CON3);
	pll_wait_stable(CMU_TOP_PLL_MMC_CON3);
	setbits_32(CMU_TOP_PLL_MMC_CON0, PLL_MUX_SEL);
	clrsetbits_32(CMU_TOP_PLL_MMC_CON1, PLL_MODE_MASK, PLL_BOOT_MODE);
}

static void clock_top_hsi0_init(uint32_t evt1)
{
	writel(CMU_DIV(evt1 ? 10 : 8), CLKCMU_HSI0_USB31_DIV);
	writel(evt1 ? HSI_SRC_SHARED2_DIV2 : HSI_SRC_SHARED0_DIV4, CLKCMU_HSI0_USB31_MUX);
	writel(CMU_DIV(6), CLKCMU_HSI0_BUS_DIV);
	writel(TOP_SRC_SHARED2_DIV2, CLKCMU_HSI0_BUS_MUX);
	writel(TOP_SRC_SHARED2, CLKCMU_HSI0_USBDP_MUX);
	writel(CMU_DIV(4), CLKCMU_HSI0_DPGTC_DIV);
	writel(HSI_SRC_SHARED2_DIV2, CLKCMU_HSI0_DPGTC_MUX);
}

void clock_hsi0_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uint32_t value;

	clock_top_hsi0_init(evt1);

	setbits_32(CMU_HSI0_BASE + PLL_CON0_MUX_CLKCMU_HSI0_BUS_USER, PLL_MUX_SEL);
	setbits_32(CMU_HSI0_BASE + PLL_CON0_MUX_CLKCMU_HSI0_USB31DRD_USER, PLL_MUX_SEL);
	setbits_32(CMU_HSI0_BASE + PLL_CON0_MUX_CLKCMU_HSI0_USBDP_DEBUG_USER, PLL_MUX_SEL);
	setbits_32(CMU_HSI0_BASE + PLL_CON0_MUX_CLKCMU_HSI0_DPGTC_USER, PLL_MUX_SEL);

	if (evt1 == 0) {
		value = readl(HSI0_MEMPG_SYSMMU_USB2);
		writel(value & ~2, HSI0_MEMPG_SYSMMU_USB2);
		value = readl(HSI0_MEMPG_USB31DRD);
		writel(value & ~2, HSI0_MEMPG_USB31DRD);
	}

	setbits_32(HSI0_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_top_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uint32_t index;

	clock_top_hsi0_init(evt1);

	writel(TOP_SRC_SHARED2, CMU_TOP_HSI1_PCIE_MUX);
	writel(CMU_DIV(3), CMU_TOP_HSI1_UFS_CARD_DIV);
	writel(HSI_SRC_SHARED0_DIV4, CMU_TOP_HSI1_UFS_CARD_MUX);
	writel(CMU_DIV(3), CMU_TOP_HSI1_UFS_EMBD_DIV);
	writel(HSI_SRC_SHARED2_DIV2, CMU_TOP_HSI1_UFS_EMBD_MUX);

	writel(TOP_SRC_SHARED2, CMU_TOP_AUD_CPU_MUX);
	writel(CMU_DIV(1), CMU_TOP_AUD_CPU_DIV);

	clock_mmc_pll_init();

	writel(CMU_DIV(16), CMU_TOP_HSI1_MMC_CARD_DIV);
	writel(MMC_SRC_PLL_MMC, CMU_TOP_HSI1_MMC_CARD_MUX);
	writel(TOP_SRC_SHARED2, CMU_TOP_HSI2_PCIE_MUX);

	writel(CMU_DIV(1), CMU_TOP_PERIC0_IP_DIV);
	writel(CMU_DIV(6), CMU_TOP_PERIC0_BUS_DIV);
	writel(TOP_SRC_SHARED2_DIV2, CMU_TOP_PERIC0_IP_MUX);
	writel(TOP_SRC_SHARED2_DIV2, CMU_TOP_PERIC0_BUS_MUX);

	writel(CMU_DIV(1), CMU_TOP_PERIC1_IP_DIV);
	writel(CMU_DIV(6), CMU_TOP_PERIC1_BUS_DIV);
	writel(TOP_SRC_SHARED2_DIV2, CMU_TOP_PERIC1_IP_MUX);
	writel(TOP_SRC_SHARED2_DIV2, CMU_TOP_PERIC1_BUS_MUX);

	writel(CMU_DIV(4), CMU_TOP_CSIS_OIS_MCU_DIV);
	writel(TOP_SRC_SHARED2_DIV2, CMU_TOP_CSIS_OIS_MCU_MUX);

	for (index = 0; index < 6; ++index)
		writel(CMU_DIV(1), CMU_TOP_CIS_DIV_BASE + index * 4);

	for (index = 0; index < 6; ++index)
		writel(CIS_SRC_OSCCLK, CMU_TOP_CIS_MUX_BASE + index * 4);
}

void clock_aud_init(void)
{
	uint32_t i;

	/* Keep BUS, BUSP, CPU and PLL dividers as configured by firmware. */
	writel(CMU_DIV(3), AUD_DIV_AUDIF);
	writel(CMU_DIV(4), AUD_DIV_CNT);
	writel(CMU_DIV(4), AUD_DIV_DMIC0);
	writel(CMU_DIV(1), AUD_DIV_DMIC1);
	writel(CMU_DIV(3), AUD_DIV_DSIF);
	writel(CMU_DIV(8), AUD_DIV_SCLK);

	for (i = 0; i < 7; i++)
		writel(CMU_DIV(4), AUD_DIV_UAIF(i));

	/* PLL_AUD1, 67.7376 MHz in the kernel rate table. */
	writel(3000, AUD_PLL1_LOCKTIME);
	clrsetbits_32(AUD_PLL1_CON5, PLL_K_MASK, PLL_K(-20665));
	writel(PLL_ENABLE | PLL_MPS(42, 1, 4), AUD_PLL1_CON3);
	pll_wait_stable(AUD_PLL1_CON3);
	clrsetbits_32(AUD_PLL1_CON1, PLL_MODE_MASK, PLL_BOOT_MODE);
	setbits_32(AUD_PLL1_CON0, PLL_MUX_SEL);

	/* CNT and UAIF0..6 select DIV_CLK_AUD_AUDIF. Leave CPU alone. */
	writel(AUD_SRC_AUDIF, AUD_MUX_CNT);
	writel(AUD_SRC_DSIF, AUD_MUX_DSIF);

	for (i = 0; i < 7; i++)
		writel(AUD_SRC_AUDIF, AUD_MUX_UAIF(i));

	if (!chipid_is_evt1())
		for (i = 0; i < 4; i++)
			clrbits_32(CMU_AUD_BASE + CMU_MEMPG(1 + i), CMU_MEMPG_BIT1);
	setbits_32(CMU_AUD_BASE + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_cmgp_init(void)
{
	const uintptr_t base = CMU_CMGP_BASE;

	cmu_write_div_table(base, cmu_cmgp_div_table, 11);
	cmu_write_mux_table(base, cmu_cmgp_mux_table, 11);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_CMGP_BUS_USER, PLL_MUX_SEL);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_CMGP_RCO_USER, PLL_MUX_SEL);
	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_csis_init(void)
{
	uint32_t index;
	const uintptr_t base = CMU_CSIS_BASE;

	cmu_write_div_table(base, cmu_csis_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_CSIS_BUS_USER, PLL_MUX_SEL);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_CSIS_OIS_MCU_USER, PLL_MUX_SEL);

	if (!chipid_is_evt1()) {
		for (index = 0; index < 7; ++index)
			clrbits_32(base + CMU_MEMPG(index), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_dns_init(void)
{
	uint32_t index;
	const uintptr_t base = CMU_DNS_BASE;

	cmu_write_div_table(base, cmu_dns_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_DNS_BUS_USER, PLL_MUX_SEL);

	if (!chipid_is_evt1()) {
		for (index = 0; index < 3; ++index)
			clrbits_32(base + CMU_MEMPG(index), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_dpu_init(void)
{
	uint32_t index;
	const uintptr_t base = CMU_DPU_BASE;

	cmu_write_div_table(base, cmu_dpu_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_DPU_BUS_USER, PLL_MUX_SEL);

	if (!chipid_is_evt1()) {
		for (index = 0; index < 10; ++index)
			clrbits_32(base + CMU_MEMPG(index), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_dsp_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uintptr_t base = evt1 != 0 ? CMU_DSP_EVT1_BASE : CMU_DSP_EVT0_BASE;

	cmu_write_div_table(base, cmu_dsp_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_DSP_BUS_USER, PLL_MUX_SEL);

	if (evt1 == 0)
		clrbits_32(base + CMU_MEMPG(1), CMU_MEMPG_BIT1);

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_dsp1_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uintptr_t base = evt1 != 0 ? CMU_DSP1_EVT1_BASE : CMU_DSP1_EVT0_BASE;

	cmu_write_div_table(base, cmu_dsp1_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_DSP1_BUS_USER, PLL_MUX_SEL);

	if (evt1 == 0)
		clrbits_32(base + CMU_MEMPG(1), CMU_MEMPG_BIT1);

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_dsp2_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	const uintptr_t base = CMU_DSP2_BASE;

	if (evt1 == 0)
		return;

	cmu_write_div_table(base, cmu_dsp2_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_DSP2_BUS_USER, PLL_MUX_SEL);
	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_dnc_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uintptr_t base = evt1 != 0 ? CMU_DNC_EVT1_BASE : CMU_DNC_EVT0_BASE;

	uint32_t index;

	cmu_write_div_table(base, cmu_dnc_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_DNC_BUS_USER, PLL_MUX_SEL);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_DNC_BUSM_USER, PLL_MUX_SEL);

	if (evt1 == 0) {
		for (index = 0; index < 8; ++index)
			clrbits_32(base + CMU_MEMPG(index + 1), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_g2d_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uint32_t index;
	const uintptr_t base = CMU_G2D_BASE;

	cmu_write_div_table(base, cmu_g2d_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_G2D_G2D_USER, PLL_MUX_SEL);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_G2D_MSCL_USER, PLL_MUX_SEL);

	if (evt1 == 0) {
		for (index = 0; index < 11; ++index)
			clrbits_32(base + CMU_MEMPG(index), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_ipp_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uint32_t index;
	const uintptr_t base = CMU_IPP_BASE;

	cmu_write_div_table(base, cmu_ipp_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_IPP_BUS_USER, PLL_MUX_SEL);

	if (evt1 == 0) {
		for (index = 0; index < 3; ++index)
			clrbits_32(base + CMU_MEMPG(index), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_itp_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	const uintptr_t base = CMU_ITP_BASE;

	cmu_write_div_table(base, cmu_itp_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_ITP_BUS_USER, PLL_MUX_SEL);

	if (evt1 == 0)
		clrbits_32(base + CMU_MEMPG(0), CMU_MEMPG_BIT1);

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_mcsc_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uint32_t index;
	const uintptr_t base = CMU_MCSC_BASE;

	cmu_write_div_table(base, cmu_mcsc_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_MCSC_BUS_USER, PLL_MUX_SEL);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_MCSC_GDC_USER, PLL_MUX_SEL);

	if (evt1 == 0) {
		setbits_32(base + PLL_CON0_MUX_CLKCMU_MCSC_MEIP_USER, PLL_MUX_SEL);
		for (index = 0; index < 8; ++index)
			clrbits_32(base + CMU_MEMPG(index), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_mfc0_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uint32_t value;
	uint32_t index;
	const uintptr_t base = CMU_MFC0_BASE;

	cmu_write_div_table(base, cmu_mfc0_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_MFC0_MFC0_USER, PLL_MUX_SEL);

	if (evt1 != 0) {
		setbits_32(base + PLL_CON0_MUX_CLKCMU_MFC0_WFD_USER, PLL_MUX_SEL);
	}

	value = readl(base + 0x3000);
	writel(value | 4, base + 0x3000);

	if (evt1 == 0) {
		for (index = 0; index < 6; ++index)
			clrbits_32(base + CMU_MEMPG(index), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_npuc_npu_init(void)
{
	uint32_t evt1 = chipid_is_evt1();

	uintptr_t npuc_base;
	uintptr_t npu_base;

	if (evt1 == 0) {
		uintptr_t base = CMU_NPU_EVT0_BASE;

		cmu_write_div_table(base, cmu_npu_div_table, 1);
		setbits_32(base + PLL_CON0_MUX_CLKCMU_NPU_BUS_USER, PLL_MUX_SEL);
		setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);

		return;
	}

	npuc_base = CMU_NPUC_BASE;
	npu_base = CMU_NPU_BASE;
	cmu_write_div_table(npuc_base, cmu_npuc_div_table, 2);
	cmu_write_div_table(npu_base, cmu_npu_div_table, 1);
	setbits_32(npuc_base + PLL_CON0_MUX_CLKCMU_NPUC_BUS_USER, PLL_MUX_SEL);
	setbits_32(npu_base + PLL_CON0_MUX_CLKCMU_NPU_BUS_USER, PLL_MUX_SEL);
	setbits_32(npuc_base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
	setbits_32(npu_base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_npu10_npu11_init(void)
{
	uint32_t evt1 = chipid_is_evt1();

	if (evt1 != 0) {
		uintptr_t npu10_base = CMU_NPU10_BASE;
		uintptr_t npu11_base = CMU_NPU11_BASE;

		cmu_write_div_table(npu10_base, cmu_npu10_div_table, 2);
		cmu_write_div_table(npu11_base, cmu_npu11_div_table, 1);
		setbits_32(npu10_base + PLL_CON0_MUX_CLKCMU_NPU10_BUS_USER, PLL_MUX_SEL);
		setbits_32(npu11_base + PLL_CON0_MUX_CLKCMU_NPU11_BUS_USER, PLL_MUX_SEL);
		setbits_32(npu10_base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
		setbits_32(npu11_base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
	} else {
		uintptr_t base = CMU_NPU1_EVT0_BASE;

		cmu_write_div_table(base, cmu_npu11_div_table, 1);
		setbits_32(base + PLL_CON0_MUX_CLKCMU_NPU1_BUS_USER, PLL_MUX_SEL);
		setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
	}
}

void clock_ssp_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uintptr_t base = evt1 != 0 ? CMU_SSP_EVT1_BASE : CMU_SSP_EVT0_BASE;

	cmu_write_div_table(base, cmu_ssp_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_SSP_BUS_USER, PLL_MUX_SEL);
	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_tnr_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uint32_t index;
	const uintptr_t base = CMU_TNR_BASE;

	cmu_write_div_table(base, cmu_tnr_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_TNR_BUS_USER, PLL_MUX_SEL);

	if (evt1 == 0) {
		for (index = 0; index < 3; ++index)
			clrbits_32(base + CMU_MEMPG(index), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_vra_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uintptr_t base = evt1 != 0 ? CMU_VRA_EVT1_BASE : CMU_VRA_EVT0_BASE;

	uint32_t index;

	cmu_write_div_table(base, cmu_vra_div_table, 1);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_VRA_BUS_USER, PLL_MUX_SEL);

	if (evt1 == 0) {
		setbits_32(base + PLL_CON0_MUX_CLKCMU_VRA_STR_USER, PLL_MUX_SEL);
		for (index = 0; index < 4; ++index)
			clrbits_32(base + CMU_MEMPG(index), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_vts_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	uint32_t index;
	const uintptr_t base = CMU_VTS_BASE;

	cmu_write_div_table(base, cmu_vts_div_table, 8);
	cmu_write_mux_table(base, cmu_vts_mux_table, 4);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_VTS_BUS_USER, PLL_MUX_SEL);

	if (evt1 == 0) {
		for (index = 0; index < 4; ++index)
			clrbits_32(base + CMU_MEMPG(index + 14), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_hsi1_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	const uintptr_t base = CMU_HSI1_BASE;
	uint32_t index;

	setbits_32(base + PLL_CON0_MUX_CLKCMU_HSI1_BUS_USER, PLL_MUX_SEL);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_HSI1_MMC_CARD_USER, PLL_MUX_SEL);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_HSI1_PCIE_USER, PLL_MUX_SEL);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_HSI1_UFS_CARD_USER, PLL_MUX_SEL);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_HSI1_UFS_EMBD_USER, PLL_MUX_SEL);
	writel(0xffffffff, 0x13020104);

	if (evt1 == 0) {
		for (index = 0; index < 5; ++index)
			clrbits_32(base + CMU_MEMPG(index + 2), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_hsi2_init(void)
{
	uint32_t evt1 = chipid_is_evt1();
	const uintptr_t base = CMU_HSI2_BASE;

	setbits_32(base + PLL_CON0_MUX_CLKCMU_HSI2_BUS_USER, PLL_MUX_SEL);
	setbits_32(base + PLL_CON0_MUX_CLKCMU_HSI2_PCIE_USER, PLL_MUX_SEL);

	if (evt1 == 0) {
		clrbits_32(base + CMU_MEMPG(1), CMU_MEMPG_BIT1);
		clrbits_32(base + CMU_MEMPG(2), CMU_MEMPG_BIT1);
	}

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_peric0_init(void)
{
	static const uint16_t muxes[] = {
		PLL_CON0_MUX_CLKCMU_PERIC0_BUS_USER,
		PLL_CON0_MUX_CLKCMU_PERIC0_UART_DBG,
		PLL_CON0_MUX_CLKCMU_PERIC0_USI00_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC0_USI01_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC0_USI02_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC0_USI03_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC0_USI04_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC0_USI05_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC0_USI13_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC0_USI14_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC0_USI15_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC0_USI_I2C_USER,
	};
	uint32_t index;
	const uintptr_t base = CMU_PERIC0_BASE;

	cmu_write_div_table(base, cmu_peric0_div_table, 11);

	for (index = 0; index < sizeof(muxes) / sizeof(muxes[0]); index++)
		setbits_32(base + muxes[index], PLL_MUX_SEL);

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

void clock_peric1_init(void)
{
	static const uint16_t muxes[] = {
		PLL_CON0_MUX_CLKCMU_PERIC1_BUS_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_UART_BT_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_USI06_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_USI07_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_USI08_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_USI09_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_USI10_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_USI11_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_USI12_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_USI16_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_USI17_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_USI18_USI_USER,
		PLL_CON0_MUX_CLKCMU_PERIC1_USI_I2C_USER,
	};
	uint32_t index;
	const uintptr_t base = CMU_PERIC1_BASE;

	cmu_write_div_table(base, cmu_peric1_div_table, 12);

	for (index = 0; index < sizeof(muxes) / sizeof(muxes[0]); index++)
		setbits_32(base + muxes[index], PLL_MUX_SEL);

	setbits_32(base + CMU_CONTROLLER_OPTION, CMU_BOOT_OPTIONS);
}

/* The upper halfword combines the opcode and immediate data. */
static inline uint32_t queue_command(uint32_t opcode, uint32_t value, uint16_t offset)
{
	return ((opcode | value) << 16) | offset;
}

static void run_top_queue(uint32_t control)
{
	writel(control | QUEUE_START, CMU_TOP_QUEUE_CTRL);

	while (readl(CMU_TOP_QUEUE_CTRL) & QUEUE_BUSY)
		;
}

void clock_top_dmc_pll_set(uint32_t selection)
{
	writel(QUEUE_LENGTH(2), MIFMIRROR_QUEUE_CTRL);
	writel(queue_command(SEQ_IM_WRITE, DDRPHY_MODE_PREFIX | selection, CMU_MIF_DDRPHY_MODE), MIFMIRROR_QUEUE_ENTRY(0));
	writel(queue_command(SEQ_UPDATE_EMA_GEARRATIO, 0, 0), MIFMIRROR_QUEUE_ENTRY(1));

	while (readl(MIFMIRROR_QUEUE_BUSY) != 0)
		;

	writel(QUEUE_LENGTH(3), CMU_TOP_QUEUE_CTRL);
	writel(queue_command(SEQ_INITIATE_DFS_SEQUENCE, 0, 0), CMU_TOP_QUEUE_ENTRY(0));
	writel(queue_command(SEQ_INITIATE_FLUSH_QUEUE_SLAVE_CMU, 0, 0), CMU_TOP_QUEUE_ENTRY(1));
	writel(queue_command(SEQ_FINISH_DFS_SEQUENCE, 0, 0), CMU_TOP_QUEUE_ENTRY(2));

	run_top_queue(QUEUE_LENGTH(3));
}

int clock_mif_init_frequency(const void *fvmap, uint32_t fvmap_size)
{
	const fvmap_header_t *header = fvmap;
	const uint8_t *table;
	uint32_t offset;
	uint32_t mux;
	uint32_t div;

	if (fvmap == 0 || fvmap_size < sizeof(*header))
		return -1;

	if (header->num_of_members <= DVFS_MIF_DIV_CLKCMU_CORE_BUS || header->init_lv >= header->num_of_lv)
		return -1;

	offset = header->o_tables +
		 (uint32_t)header->num_of_members * header->init_lv;
	if (offset > fvmap_size || fvmap_size - offset <= DVFS_MIF_DIV_CLKCMU_CORE_BUS)
		return -1;

	table = (const uint8_t *)fvmap + offset;
	mux = queue_command(SEQ_IM_WRITE_POLLING, table[DVFS_MIF_MUX_CLKCMU_CORE_BUS], CMU_TOP_MUX_CLKCMU_CORE_BUS);
	div = queue_command(SEQ_IM_WRITE_POLLING, table[DVFS_MIF_DIV_CLKCMU_CORE_BUS], CMU_TOP_DIV_CLKCMU_CORE_BUS);

	writel(0, CMU_TOP_QUEUE_CTRL);
	writel(queue_command(SEQ_IM_WRITE_POLLING, MIF_DDRPHY2X_MAIN, CMU_MIF_PLL_CON0_CLKMUX_MIF_DDRPHY2X), MIFMIRROR_QUEUE_ENTRY(0));
	writel(queue_command(SEQ_IM_WRITE, 0, CMU_MIF_DDRPHY_MODE), MIFMIRROR_QUEUE_ENTRY(1));
	writel(queue_command(SEQ_UPDATE_EMA_GEARRATIO, 0, 0), MIFMIRROR_QUEUE_ENTRY(2));
	writel(QUEUE_LENGTH(3), MIFMIRROR_QUEUE_CTRL);

	writel(queue_command(SEQ_INITIATE_DFS_SEQUENCE, 0, 0), CMU_TOP_QUEUE_ENTRY(0));
	/* Apply a nonzero divider before switching the core bus parent. */
	if (table[DVFS_MIF_DIV_CLKCMU_CORE_BUS]) {
		writel(div, CMU_TOP_QUEUE_ENTRY(1));
		writel(mux, CMU_TOP_QUEUE_ENTRY(2));
	} else {
		writel(mux, CMU_TOP_QUEUE_ENTRY(1));
		writel(div, CMU_TOP_QUEUE_ENTRY(2));
	}

	writel(queue_command(SEQ_INITIATE_FLUSH_QUEUE_SLAVE_CMU, 0, 0), CMU_TOP_QUEUE_ENTRY(3));
	writel(queue_command(SEQ_FINISH_DFS_SEQUENCE, 0, 0), CMU_TOP_QUEUE_ENTRY(4));

	run_top_queue(QUEUE_LENGTH(5) | QUEUE_INIT_FREQ);

	return 0;
}
