#pragma once

/* SMC FIDs */
#define SMC_CMD_REG (-101)
#define SMC_LOAD_UBOOT (-230)
#define SMC_COLDBOOT (-231)
#define SMC_WARMBOOT (-232)
#define SMC_CHECK_SECOND_BOOT (-233)
#define SMC_LOAD_PM_TEST_BIN (-244)

/* SMC_CMD_REG encodes the access class and a word address. */
#define SMC_REG_CLASS_SFR_R 0xc0000000
#define SMC_REG_CLASS_SFR_W 0x40000000
#define SMC_REG_ID_SFR_R(addr) (SMC_REG_CLASS_SFR_R | ((addr) >> 2))
#define SMC_REG_ID_SFR_W(addr) (SMC_REG_CLASS_SFR_W | ((addr) >> 2))

/* Test binary types */
#define TEST_BIN_ECT 0
#define TEST_BIN_ACPM 1

/* Test binary load options */
#define TEST_BIN_LOAD_HEAD 0
#define TEST_BIN_LOAD_SKIP 1
#define TEST_BIN_LOAD_ALL 2
