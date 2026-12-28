CROSS_COMPILE ?= aarch64-linux-gnu-
CC := $(CROSS_COMPILE)gcc
LD := $(CROSS_COMPILE)ld
OBJCOPY := $(CROSS_COMPILE)objcopy
PYTHON ?= python3

BUILD_TYPE ?= DEBUG
LTOFLAGS :=
ifeq ($(BUILD_TYPE),RELEASE)
LTOFLAGS := -flto=auto
else ifneq ($(BUILD_TYPE),DEBUG)
$(error BUILD_TYPE must be DEBUG or RELEASE)
endif

BUILD := build
BUILD_CONFIG := $(BUILD)/.config-$(BUILD_TYPE)
CPPFLAGS := -Iinclude
CFLAGS := -march=armv8-a -mgeneral-regs-only -mstrict-align -Os -g -ffreestanding -fno-builtin \
          -fno-stack-protector -fno-pic -fno-plt -fno-common -Wall -Wextra \
          -Werror -MMD -MP -ffunction-sections -fdata-sections -fstack-usage $(LTOFLAGS)
ASFLAGS := -march=armv8-a -g -ffreestanding
LDFLAGS := -dumpdir $(BUILD)/ -nostdlib -static -Wl,--build-id=none -Wl,-Map,Kisho.map \
           -Wl,-T,linker/linker.lds -Wl,--gc-sections

PAYLOAD_SIZE_LIMIT := 441856

C_SOURCES := core/main.c core/memory.c core/strings.c core/blob.c
C_SOURCES += boot/handoff.c boot/early.c boot/cmu_dmc.c
C_SOURCES += drivers/acpm/acpm.c drivers/acpm/asv.c drivers/acpm/dvfs.c drivers/acpm/cpupll.c
C_SOURCES += drivers/acpm/fvmap.c drivers/acpm/boot.c drivers/acpm/debug.c
C_SOURCES += drivers/acpm/mailbox.c
C_SOURCES += drivers/ect/ect.c
C_SOURCES += drivers/pmu/pmu.c
C_SOURCES += drivers/gpio/gpio.c
C_SOURCES += drivers/pmic/pmic.c
C_SOURCES += drivers/speedy/speedy.c
C_SOURCES += drivers/chipid/chipid.c
C_SOURCES += drivers/clock/clock.c drivers/clock/sequence.c
C_SOURCES += drivers/dmc/dmc.c drivers/dmc/poll.c drivers/dmc/log.c drivers/dmc/mc.c
C_SOURCES += drivers/dmc/phy.c drivers/dmc/timing.c drivers/dmc/dram.c drivers/dmc/retention.c
C_SOURCES += drivers/uart/uart.c
C_SOURCES += drivers/dmc/identification.c drivers/dmc/timing_state.c drivers/dmc/diagnostics.c
C_SOURCES += drivers/dmc/discovery.c drivers/dmc/voltage.c drivers/dmc/low_frequency.c
C_SOURCES += drivers/dmc/training.c drivers/dmc/vref_algo.c drivers/dmc/dbi.c
C_SOURCES += drivers/dmc/training_status.c drivers/dmc/phy_control.c
C_SOURCES += drivers/mct/mct.c
C_SOURCES += drivers/dmc/dca.c drivers/dmc/postset.c
C_SOURCES += boot/publication.c
C_SOURCES += drivers/ect/native.c

ASM_SOURCES := arch/arm64/start.S arch/arm64/arch.S arch/arm64/smc.S arch/arm64/vectors.S arch/arm64/cache.S
ASM_SOURCES += boot/sg/image.S
OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(C_SOURCES)) \
           $(patsubst %.S,$(BUILD)/%.o,$(ASM_SOURCES)) \
           $(BUILD)/blobs/acpm_framework.o $(BUILD)/blobs/acpm_plugins.o \
           $(BUILD)/blobs/ect.o $(BUILD)/blobs/acpm_debug_core.o

.DELETE_ON_ERROR:
.PHONY: all clean image-check blobs-check ect-check
all: image-check

image-check: Kisho.bin
	@size=$$(wc -c < $<); \
	if [ $$size -gt $(PAYLOAD_SIZE_LIMIT) ]; then \
		echo "$<: $$size bytes exceeds $(PAYLOAD_SIZE_LIMIT) (footer reserved)" >&2; \
		exit 1; \
	fi; \
	echo "$<: $$size/$(PAYLOAD_SIZE_LIMIT) bytes"

Kisho.elf: $(OBJECTS) linker/linker.lds
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJECTS) -lgcc

Kisho.bin: Kisho.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/%.o: %.c Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(BUILD)/core/memory.o: core/memory.c Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(filter-out -flto%,$(CFLAGS)) -c -o $@ $<

$(BUILD)/drivers/acpm/cpupll.o: drivers/acpm/cpupll.c Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(filter-out -mgeneral-regs-only -mstrict-align,$(CFLAGS)) -c -o $@ $<

$(BUILD)/drivers/dmc/postset.o: drivers/dmc/postset.c Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(filter-out -mgeneral-regs-only -mstrict-align,$(CFLAGS)) -c -o $@ $<

$(BUILD)/%.o: %.S Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(ASFLAGS) -c -o $@ $<

$(BUILD)/sg/chipid.o: drivers/chipid/chipid.c Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DSG_BUILD -c -o $@ $<

$(BUILD)/sg/main.o: boot/sg/main.c Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(BUILD)/sg/start.o: boot/sg/start.S Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(ASFLAGS) -c -o $@ $<

$(BUILD)/sg/sg.elf: $(BUILD)/sg/start.o $(BUILD)/sg/main.o $(BUILD)/sg/chipid.o $(BUILD)/drivers/clock/clock.o $(BUILD)/drivers/clock/sequence.o $(BUILD)/arch/arm64/vectors.o linker/sg.lds
	$(CC) $(LTOFLAGS) -nostdlib -static -Wl,--build-id=none,--gc-sections,-T,linker/sg.lds -Wl,-Map,$(BUILD)/sg/sg.map -o $@ $(filter %.o,$^)

$(BUILD)/sg/sg.bin: $(BUILD)/sg/sg.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/boot/sg/image.o: boot/sg/image.S $(BUILD)/sg/sg.bin Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(ASFLAGS) -c -o $@ $<

$(BUILD)/blobs/acpm_framework.o: blobs/acpm_framework.bin Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(LD) -r -b binary -o $@ $<

$(BUILD)/blobs/acpm_plugins.o: blobs/acpm_plugins.bin Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(LD) -r -b binary -o $@ $<

$(BUILD)/blobs/ect.o: blobs/ect.bin Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(LD) -r -b binary -o $@ $<
	$(OBJCOPY) --rename-section .data=.data.ect,alloc,load,data,contents $@

$(BUILD)/blobs/acpm_debug_core.o: blobs/acpm_debug_core.bin Makefile $(BUILD_CONFIG)
	@mkdir -p $(dir $@)
	$(LD) -r -b binary -o $@ $<
	$(OBJCOPY) --rename-section .data=.acpm_debug_core,alloc,load,readonly,data,contents $@

$(BUILD_CONFIG):
	@mkdir -p $(BUILD)
	@rm -f $(BUILD)/.config-DEBUG $(BUILD)/.config-RELEASE
	@touch $@

clean:
	rm -rf $(BUILD) Kisho.elf Kisho.bin Kisho.map

-include $(OBJECTS:.o=.d) $(BUILD)/sg/main.d $(BUILD)/sg/chipid.d
