#include <drivers/chipid/chipid.h>
#include <drivers/clock/clock.h>
#include <drivers/clock/clock_blocks.h>

static void clock_init_io(void)
{
	clock_hsi1_init();
	clock_hsi2_init();

	clock_peric0_init();
	clock_peric1_init();
}

void clock_init_post_dmc(void)
{
	clock_top_init();

	clock_aud_init();
	clock_cmgp_init();
	clock_csis_init();
	clock_dns_init();
	clock_dpu_init();
	clock_dsp_init();
	clock_dsp1_init();
	clock_dsp2_init();
	clock_dnc_init();
	clock_g2d_init();
	clock_ipp_init();
	clock_itp_init();
	clock_mcsc_init();
	clock_mfc0_init();
	clock_npuc_npu_init();
	clock_npu10_npu11_init();
	clock_ssp_init();
	clock_tnr_init();
	clock_vra_init();
	clock_vts_init();

	clock_init_io();
}

/* SleepGo restores only the top and I/O clocks. */
void clock_init_sleepgo(void)
{
	chipid_latch_evt1();
	clock_top_init();

	clock_init_io();
}
