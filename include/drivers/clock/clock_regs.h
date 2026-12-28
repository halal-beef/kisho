#pragma once

#include <stdint.h>

#define CMU_TOP_BASE                                0x1a330000
#define CMU_CMGP_BASE                               0x15c00000
#define CMU_CSIS_BASE                               0x17000000
#define CMU_DNS_BASE                                0x17500000
#define CMU_DPU_BASE                                0x19000000
#define CMU_DSP2_BASE                               0x19a00000
#define CMU_G2D_BASE                                0x18a00000
#define CMU_IPP_BASE                                0x17300000
#define CMU_ITP_BASE                                0x17400000
#define CMU_MCSC_BASE                               0x18200000
#define CMU_MFC0_BASE                               0x18600000
#define CMU_TNR_BASE                                0x17700000
#define CMU_VTS_BASE                                0x15500000
#define CMU_HSI1_BASE                               0x13000000
#define CMU_HSI2_BASE                               0x13c00000
#define CMU_DSP_EVT1_BASE                           0x19800000
#define CMU_DSP_EVT0_BASE                           0x17c00000
#define CMU_DSP1_EVT1_BASE                          0x19900000
#define CMU_DSP1_EVT0_BASE                          0x17d00000
#define CMU_DNC_EVT1_BASE                           0x19600000
#define CMU_DNC_EVT0_BASE                           0x19400000
#define CMU_NPU_EVT0_BASE                           0x17e00000
#define CMU_NPUC_BASE                               0x17c00000
#define CMU_NPU_BASE                                0x17d00000
#define CMU_NPU1_EVT0_BASE                          0x17f00000
#define CMU_NPU11_BASE                              0x17f00000
#define CMU_NPU10_BASE                              0x17e00000
#define CMU_SSP_EVT1_BASE                           0x18800000
#define CMU_SSP_EVT0_BASE                           0x19600000
#define CMU_VRA_EVT1_BASE                           0x18000000
#define CMU_VRA_EVT0_BASE                           0x17600000
#define CMU_PERIC0_BASE                             0x10400000
#define CMU_PERIC1_BASE                             0x10700000
#define CMU_CORE_BASE                               0x1a030000
#define CMU_APM_BASE                                0x15800000
#define CMU_BUS0_BASE                               0x1a300000
#define CMU_BUS1_BASE                               0x1a400000
#define CMU_HSI0_BASE                               0x10a00000
#define CMU_AUD_BASE                                0x18c00000
#define CMU_MIF_BASE                                0x1bc00000
#define CMU_CPUCL0_BASE                             0x1d020000
#define CMU_CPUCL1_BASE                             0x1d030000
#define CMU_CPUCL2_BASE                             0x1d200000

/* TOP Registers */
#define CLKCMU_HSI0_BUS_MUX                         (CMU_TOP_BASE + 0x1078)
#define CLKCMU_HSI0_DPGTC_MUX                       (CMU_TOP_BASE + 0x107c)
#define CLKCMU_HSI0_USB31_MUX                       (CMU_TOP_BASE + 0x1080)
#define CLKCMU_HSI0_USBDP_MUX                       (CMU_TOP_BASE + 0x1084)
#define CLKCMU_HSI0_BUS_DIV                         (CMU_TOP_BASE + 0x1870)
#define CLKCMU_HSI0_DPGTC_DIV                       (CMU_TOP_BASE + 0x1874)
#define CLKCMU_HSI0_USB31_DIV                       (CMU_TOP_BASE + 0x1878)
#define HSI0_CONTROLLER_OPTION                      (CMU_HSI0_BASE + CMU_CONTROLLER_OPTION)
#define HSI0_MEMPG_SYSMMU_USB2                      (CMU_HSI0_BASE + CMU_MEMPG(1))
#define HSI0_MEMPG_USB31DRD                         (CMU_HSI0_BASE + CMU_MEMPG(2))

/* Offsets from CMU_TOP_BASE, not absolute addresses. */
#define CMU_TOP_MUX_CLKCMU_CORE_BUS                 0x1034
#define CMU_TOP_DIV_CLKCMU_CORE_BUS                 0x1830

#define CMU_TOP_PLL_G3D_CON3                        (CMU_TOP_BASE + 0x010c)
#define CMU_TOP_PLL_SHARED1_CON3                    (CMU_TOP_BASE + 0x01cc)
#define CMU_TOP_PLL_SHARED3_CON3                    (CMU_TOP_BASE + 0x024c)
#define CMU_TOP_PLL_MMC_CON0                        (CMU_TOP_BASE + 0x0140)
#define CMU_TOP_PLL_MMC_CON1                        (CMU_TOP_BASE + 0x0144)
#define CMU_TOP_PLL_MMC_CON3                        (CMU_TOP_BASE + 0x014c)
#define CMU_TOP_PLL_MMC_CON5                        (CMU_TOP_BASE + 0x0154)
#define CMU_TOP_PLL_MMC_LOCKTIME                    (CMU_TOP_BASE + 0x0004)
#define CMU_TOP_HSI1_UFS_CARD_MUX                   (CMU_TOP_BASE + 0x1094)
#define CMU_TOP_HSI1_PCIE_MUX                       (CMU_TOP_BASE + 0x1090)
#define CMU_TOP_HSI1_UFS_CARD_DIV                   (CMU_TOP_BASE + 0x188c)
#define CMU_TOP_HSI1_UFS_EMBD_MUX                   (CMU_TOP_BASE + 0x1098)
#define CMU_TOP_HSI1_UFS_EMBD_DIV                   (CMU_TOP_BASE + 0x1890)
#define CMU_TOP_HSI1_MMC_CARD_MUX                   (CMU_TOP_BASE + 0x108c)
#define CMU_TOP_HSI1_MMC_CARD_DIV                   (CMU_TOP_BASE + 0x1884)
#define CMU_TOP_HSI2_PCIE_MUX                       (CMU_TOP_BASE + 0x10a0)
#define CMU_TOP_AUD_CPU_MUX                         (CMU_TOP_BASE + 0x1008)
#define CMU_TOP_AUD_CPU_DIV                         (CMU_TOP_BASE + 0x1804)
#define CMU_TOP_PERIC0_IP_MUX                       (CMU_TOP_BASE + 0x10d0)
#define CMU_TOP_PERIC0_IP_DIV                       (CMU_TOP_BASE + 0x18c8)
#define CMU_TOP_PERIC0_BUS_MUX                      (CMU_TOP_BASE + 0x10cc)
#define CMU_TOP_PERIC0_BUS_DIV                      (CMU_TOP_BASE + 0x18c4)
#define CMU_TOP_PERIC1_IP_MUX                       (CMU_TOP_BASE + 0x10d8)
#define CMU_TOP_PERIC1_IP_DIV                       (CMU_TOP_BASE + 0x18d0)
#define CMU_TOP_PERIC1_BUS_MUX                      (CMU_TOP_BASE + 0x10d4)
#define CMU_TOP_PERIC1_BUS_DIV                      (CMU_TOP_BASE + 0x18cc)
#define CMU_TOP_CSIS_OIS_MCU_MUX                    (CMU_TOP_BASE + 0x1050)
#define CMU_TOP_CSIS_OIS_MCU_DIV                    (CMU_TOP_BASE + 0x184c)
#define CMU_TOP_CIS_MUX_BASE                        (CMU_TOP_BASE + 0x1018)
#define CMU_TOP_CIS_DIV_BASE                        (CMU_TOP_BASE + 0x1814)
#define CMU_TOP_QUEUE_CTRL                          (CMU_TOP_BASE + 0x3c00)
#define CMU_TOP_QUEUE_ENTRY(i)                      (CMU_TOP_BASE + 0x3c10 + (i) * 4)

#define MIFMIRROR_QUEUE_CTRL                        (CMU_TOP_BASE + 0x3e00)
#define MIFMIRROR_QUEUE_ENTRY(i)                    (CMU_TOP_BASE + 0x3e10 + (i) * 4)
#define MIFMIRROR_QUEUE_BUSY                        (CMU_TOP_BASE + 0x3e30)

/* AUD Registers */
#define AUD_PLL1_LOCKTIME                           (CMU_AUD_BASE + 0x004)
#define AUD_PLL1_CON0                               (CMU_AUD_BASE + 0x140)
#define AUD_PLL1_CON1                               (CMU_AUD_BASE + 0x144)
#define AUD_PLL1_CON3                               (CMU_AUD_BASE + 0x14c)
#define AUD_PLL1_CON5                               (CMU_AUD_BASE + 0x154)
#define AUD_MUX_CNT                                 (CMU_AUD_BASE + 0x1000)
#define AUD_MUX_DSIF                                (CMU_AUD_BASE + 0x1008)
#define AUD_MUX_UAIF(i)                             (CMU_AUD_BASE + 0x100c + (i) * 4)
#define AUD_DIV_AUDIF                               (CMU_AUD_BASE + 0x1800)
#define AUD_DIV_CNT                                 (CMU_AUD_BASE + 0x180c)
#define AUD_DIV_DMIC0                               (CMU_AUD_BASE + 0x1818)
#define AUD_DIV_DMIC1                               (CMU_AUD_BASE + 0x181c)
#define AUD_DIV_DSIF                                (CMU_AUD_BASE + 0x1820)
#define AUD_DIV_SCLK                                (CMU_AUD_BASE + 0x1828)
#define AUD_DIV_UAIF(i)                             (CMU_AUD_BASE + 0x182c + (i) * 4)

#define QUEUE_START                                 (1 << 0)
#define QUEUE_LENGTH(count)                         (((count) - 1) << 4)
#define QUEUE_BUSY                                  (1 << 8)
/* Stock sets bit 9 only for the initial frequency sequence. */
#define QUEUE_INIT_FREQ                             (1 << 9)

/* CMU sequencer opcodes */
#define SEQ_IM_WRITE                                0x1000
#define SEQ_IM_WRITE_POLLING                        0x1200
#define SEQ_INITIATE_DFS_SEQUENCE                   0x8002
#define SEQ_FINISH_DFS_SEQUENCE                     0x8003
#define SEQ_INITIATE_FLUSH_QUEUE_SLAVE_CMU          0x8004
#define SEQ_UPDATE_EMA_GEARRATIO                    0x8005

/* Queue operands are offsets within the target CMU. */
#define CMU_MIF_PLL_CON0_CLKMUX_MIF_DDRPHY2X        0x0600
#define CMU_MIF_DDRPHY_MODE                         0x0a08
#define MIF_DDRPHY2X_MAIN                           (2 << 4)
#define DDRPHY_MODE_PREFIX                          0xf0

#define CMU_MIF_PLL_CON3                            (CMU_MIF_BASE + 0x010c)
#define CMU_CPUCL0_PLL_CON3                         (CMU_CPUCL0_BASE + 0x010c)
#define CMU_CPUCL1_PLL_CON3                         (CMU_CPUCL1_BASE + 0x010c)
#define CCMU_CPUCL2_PLL_CON3                        (CMU_CPUCL2_BASE + 0x005c)

#define PLL_LOCK_OFFSET                             0x0000
#define CPUCL2_PLL_LOCK_OFFSET                      0x004c
#define SHARED1_PLL_LOCK_OFFSET                     0x000c
#define SHARED3_PLL_LOCK_OFFSET                     0x0014

#define CMU_DIV(divisor)                            ((divisor) - 1)
#define HSI_SRC_SHARED0_DIV4                        1
#define HSI_SRC_SHARED2_DIV2                        2
#define TOP_SRC_SHARED2_DIV2                        1
#define TOP_SRC_SHARED2                             1
#define MMC_SRC_PLL_MMC                             2
#define CIS_SRC_OSCCLK                              0

#define PLL_ENABLE                                  ((uint32_t)1 << 31)
#define PLL_STABLE                                  (1 << 29)
#define PLL_MUX_SEL                                 (1 << 4)
#define PLL_MPS(m, p, s)                            (((m) << 16) | ((p) << 8) | (s))
#define PLL_K_MASK                                  0xffff
#define PLL_K(k)                                    ((uint16_t)(k))

#define PLL_MODE_MASK                               0x30000003
#define PLL_MANUAL_MODE                             2
#define PLL_BOOT_MODE                               0x10000001

#define CMU_CONTROLLER_OPTION                       0x800
#define CMU_BOOT_OPTIONS                            0xf1000000

#define CMU_MEMPG(i)                                (0x3000 + (i) * 4)
#define CMU_MEMPG_BIT1                              (1 << 1)

#define AUD_SRC_AUDIF                               0
#define AUD_SRC_DSIF                                0



/* User mux offsets from each CMU base, from Exynos9830 CAL cmucal-sfr.c.
 * Parents follow cmucal-node.c in PLL_MUX_SEL order (clear, set).
 * MCSC_MEIP, VRA_STR and NPU1 are EVT0 only.
 */

/* OSCCLK_RCO_APM, CLKCMU_APM_BUS */
#define PLL_CON0_MUX_CLKCMU_APM_BUS_USER            0x600

/* OSCCLK_BUS0, CLKCMU_BUS0_BUS */
#define PLL_CON0_MUX_CLKCMU_BUS0_BUS_USER           0x600

/* OSCCLK_BUS1, CLKCMU_BUS1_BUS */
#define PLL_CON0_MUX_CLKCMU_BUS1_BUS_USER           0x600

/* OSCCLK_BUS1, CLKCMU_BUS1_SSS */
#define PLL_CON0_MUX_CLKCMU_BUS1_SSS_USER           0x610

/* OSCCLK_RCO_CMGP, CLKCMU_CMGP_BUS */
#define PLL_CON0_MUX_CLKCMU_CMGP_BUS_USER           0x600

/* OSCCLK_RCO_CMGP, CLK_RCO_CMGP */
#define PLL_CON0_MUX_CLKCMU_CMGP_RCO_USER           0x610

/* OSCCLK_CORE, CLKCMU_CORE_BUS */
#define PLL_CON0_MUX_CLKCMU_CORE_BUS_USER           0x600

/* OSCCLK_CSIS, CLKCMU_CSIS_BUS */
#define PLL_CON0_MUX_CLKCMU_CSIS_BUS_USER           0x600

/* OSCCLK_CSIS, CLKCMU_CSIS_OIS_MCU */
#define PLL_CON0_MUX_CLKCMU_CSIS_OIS_MCU_USER       0x610

/* OSCCLK_DNC, CLKCMU_DNC_BUSM */
#define PLL_CON0_MUX_CLKCMU_DNC_BUSM_USER           0x600

/* OSCCLK_DNC, CLKCMU_DNC_BUS */
#define PLL_CON0_MUX_CLKCMU_DNC_BUS_USER            0x610

/* OSCCLK_DNS, CLKCMU_DNS_BUS */
#define PLL_CON0_MUX_CLKCMU_DNS_BUS_USER            0x600

/* OSCCLK_DPU, CLKCMU_DPU_BUS */
#define PLL_CON0_MUX_CLKCMU_DPU_BUS_USER            0x600

/* OSCCLK_DSP, CLKCMU_DSP_BUS */
#define PLL_CON0_MUX_CLKCMU_DSP_BUS_USER            0x600

/* OSCCLK_DSP1, CLKCMU_DSP_BUS */
#define PLL_CON0_MUX_CLKCMU_DSP1_BUS_USER           0x600

/* OSCCLK_DSP2, CLKCMU_DSP_BUS */
#define PLL_CON0_MUX_CLKCMU_DSP2_BUS_USER           0x600

/* OSCCLK_G2D, CLKCMU_G2D_G2D */
#define PLL_CON0_MUX_CLKCMU_G2D_G2D_USER            0x600

/* OSCCLK_G2D, CLKCMU_G2D_MSCL */
#define PLL_CON0_MUX_CLKCMU_G2D_MSCL_USER           0x610

/* OSCCLK_HSI0, CLKCMU_HSI0_BUS */
#define PLL_CON0_MUX_CLKCMU_HSI0_BUS_USER           0x600

/* OSCCLK_HSI0, CLKCMU_HSI0_DPGTC */
#define PLL_CON0_MUX_CLKCMU_HSI0_DPGTC_USER         0x610

/* OSCCLK_HSI0, CLKCMU_HSI0_USB31DRD */
#define PLL_CON0_MUX_CLKCMU_HSI0_USB31DRD_USER      0x620

/* OSCCLK_HSI0, CLKCMU_HSI0_USBDP_DEBUG */
#define PLL_CON0_MUX_CLKCMU_HSI0_USBDP_DEBUG_USER   0x630

/* OSCCLK_HSI1, CLKCMU_HSI1_BUS */
#define PLL_CON0_MUX_CLKCMU_HSI1_BUS_USER           0x600

/* OSCCLK_HSI1, CLKCMU_HSI1_MMC_CARD */
#define PLL_CON0_MUX_CLKCMU_HSI1_MMC_CARD_USER      0x610

/* OSCCLK_HSI1, CLKCMU_HSI1_PCIE */
#define PLL_CON0_MUX_CLKCMU_HSI1_PCIE_USER          0x620

/* OSCCLK_HSI1, CLKCMU_HSI1_UFS_CARD */
#define PLL_CON0_MUX_CLKCMU_HSI1_UFS_CARD_USER      0x630

/* OSCCLK_HSI1, CLKCMU_HSI1_UFS_EMBD */
#define PLL_CON0_MUX_CLKCMU_HSI1_UFS_EMBD_USER      0x640

/* OSCCLK_HSI2, CLKCMU_HSI2_BUS */
#define PLL_CON0_MUX_CLKCMU_HSI2_BUS_USER           0x600

/* OSCCLK_HSI2, CLKCMU_HSI2_PCIE */
#define PLL_CON0_MUX_CLKCMU_HSI2_PCIE_USER          0x610

/* OSCCLK_IPP, CLKCMU_IPP_BUS */
#define PLL_CON0_MUX_CLKCMU_IPP_BUS_USER            0x600

/* OSCCLK_ITP, CLKCMU_ITP_BUS */
#define PLL_CON0_MUX_CLKCMU_ITP_BUS_USER            0x600

/* OSCCLK_MCSC, CLKCMU_MCSC_BUS */
#define PLL_CON0_MUX_CLKCMU_MCSC_BUS_USER           0x600

/* OSCCLK_MCSC, CLKCMU_MCSC_GDC */
#define PLL_CON0_MUX_CLKCMU_MCSC_GDC_USER           0x610

/* OSCCLK_MCSC, CLKCMU_MCSC_MEIP */
#define PLL_CON0_MUX_CLKCMU_MCSC_MEIP_USER          0x620

/* OSCCLK_MFC0, CLKCMU_MFC0_MFC0 */
#define PLL_CON0_MUX_CLKCMU_MFC0_MFC0_USER          0x600

/* OSCCLK_MFC0, CLKCMU_MFC0_WFD */
#define PLL_CON0_MUX_CLKCMU_MFC0_WFD_USER           0x610

/* OSCCLK_NPU, CLKCMU_NPU_BUS */
#define PLL_CON0_MUX_CLKCMU_NPU_BUS_USER            0x600

/* OSCCLK_NPU1, CLKCMU_NPU_BUS */
#define PLL_CON0_MUX_CLKCMU_NPU1_BUS_USER           0x600

/* OSCCLK_NPU10, CLKCMU_NPU_BUS */
#define PLL_CON0_MUX_CLKCMU_NPU10_BUS_USER          0x600

/* OSCCLK_NPU11, CLKCMU_NPU_BUS */
#define PLL_CON0_MUX_CLKCMU_NPU11_BUS_USER          0x600

/* OSCCLK_NPUC, CLKCMU_NPU_BUS */
#define PLL_CON0_MUX_CLKCMU_NPUC_BUS_USER           0x600

/* OSCCLK_PERIC0, CLKCMU_PERIC0_BUS */
#define PLL_CON0_MUX_CLKCMU_PERIC0_BUS_USER         0x600

/* OSCCLK_PERIC0, CLKCMU_PERIC0_IP */
#define PLL_CON0_MUX_CLKCMU_PERIC0_UART_DBG         0x610
#define PLL_CON0_MUX_CLKCMU_PERIC0_USI00_USI_USER   0x620
#define PLL_CON0_MUX_CLKCMU_PERIC0_USI01_USI_USER   0x630
#define PLL_CON0_MUX_CLKCMU_PERIC0_USI02_USI_USER   0x640
#define PLL_CON0_MUX_CLKCMU_PERIC0_USI03_USI_USER   0x650
#define PLL_CON0_MUX_CLKCMU_PERIC0_USI04_USI_USER   0x660
#define PLL_CON0_MUX_CLKCMU_PERIC0_USI05_USI_USER   0x670
#define PLL_CON0_MUX_CLKCMU_PERIC0_USI13_USI_USER   0x680
#define PLL_CON0_MUX_CLKCMU_PERIC0_USI14_USI_USER   0x690
#define PLL_CON0_MUX_CLKCMU_PERIC0_USI15_USI_USER   0x6a0
#define PLL_CON0_MUX_CLKCMU_PERIC0_USI_I2C_USER     0x6b0

/* OSCCLK_PERIC1, CLKCMU_PERIC1_BUS */
#define PLL_CON0_MUX_CLKCMU_PERIC1_BUS_USER         0x600

/* OSCCLK_PERIC1, CLKCMU_PERIC1_IP */
#define PLL_CON0_MUX_CLKCMU_PERIC1_UART_BT_USER     0x610
#define PLL_CON0_MUX_CLKCMU_PERIC1_USI06_USI_USER   0x620
#define PLL_CON0_MUX_CLKCMU_PERIC1_USI07_USI_USER   0x630
#define PLL_CON0_MUX_CLKCMU_PERIC1_USI08_USI_USER   0x640
#define PLL_CON0_MUX_CLKCMU_PERIC1_USI09_USI_USER   0x650
#define PLL_CON0_MUX_CLKCMU_PERIC1_USI10_USI_USER   0x660
#define PLL_CON0_MUX_CLKCMU_PERIC1_USI11_USI_USER   0x670
#define PLL_CON0_MUX_CLKCMU_PERIC1_USI12_USI_USER   0x680
#define PLL_CON0_MUX_CLKCMU_PERIC1_USI16_USI_USER   0x690
#define PLL_CON0_MUX_CLKCMU_PERIC1_USI17_USI_USER   0x6a0
#define PLL_CON0_MUX_CLKCMU_PERIC1_USI18_USI_USER   0x6b0
#define PLL_CON0_MUX_CLKCMU_PERIC1_USI_I2C_USER     0x6c0

/* OSCCLK_SSP, CLKCMU_SSP_BUS */
#define PLL_CON0_MUX_CLKCMU_SSP_BUS_USER            0x600

/* OSCCLK_TNR, CLKCMU_TNR_BUS */
#define PLL_CON0_MUX_CLKCMU_TNR_BUS_USER            0x600

/* OSCCLK_VRA, CLKCMU_VRA_BUS */
#define PLL_CON0_MUX_CLKCMU_VRA_BUS_USER            0x600

/* OSCCLK_VRA, CLKCMU_VRA_STR */
#define PLL_CON0_MUX_CLKCMU_VRA_STR_USER            0x610

/* OSCCLK_RCO_VTS, CLKCMU_VTS_BUS */
#define PLL_CON0_MUX_CLKCMU_VTS_BUS_USER            0x620