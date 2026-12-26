# SPDX-License-Identifier: GPL-3.0-only
CC = gcc
CXX = g++
LD = ld
HOST_CXX ?= c++
HOST_CC ?= cc
PYTHON ?= python3
BUILD = build
FLAGS = -m32 -march=pentium-m -Os -ffreestanding -fno-builtin -fno-pie \
 -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables \
 -mno-sse -mno-mmx -msoft-float -Wall -Wextra -Werror
CPPFLAGS_ATV = -std=c++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics
COMMON = $(BUILD)/entry.o $(BUILD)/bootargs.o $(BUILD)/console.o \
 $(BUILD)/desktop.o $(BUILD)/runtime.o
DEPS = desktop.hpp bootargs.h console.h ../../../main/burrows_session.hpp \
 ../../../apps/tesseragrid/engine.h

.PHONY: all check clean emulator-test
all: $(BUILD)/mach_kernel $(BUILD)/mach_kernel.qemu

$(BUILD):
	mkdir -p $@
$(BUILD)/entry.o: entry.S | $(BUILD)
	$(CC) $(FLAGS) -c $< -o $@
$(BUILD)/%.o: %.c bootargs.h console.h | $(BUILD)
	$(CC) $(FLAGS) -c $< -o $@
$(BUILD)/desktop.o: desktop.cpp $(DEPS) | $(BUILD)
	$(CXX) $(FLAGS) $(CPPFLAGS_ATV) -c $< -o $@
$(BUILD)/boot.o: boot.cpp $(DEPS) | $(BUILD)
	$(CXX) $(FLAGS) $(CPPFLAGS_ATV) -c $< -o $@
$(BUILD)/boot-qemu.o: boot.cpp $(DEPS) | $(BUILD)
	$(CXX) $(FLAGS) $(CPPFLAGS_ATV) -DVEGA_QEMU_KEYS -c $< -o $@
$(BUILD)/desktop.elf: $(COMMON) $(BUILD)/boot.o probe.ld
	$(LD) -m elf_i386 --build-id=none -T probe.ld -o $@ $(COMMON) $(BUILD)/boot.o
$(BUILD)/desktop-qemu.elf: $(COMMON) $(BUILD)/boot-qemu.o probe.ld
	$(LD) -m elf_i386 --build-id=none -T probe.ld -o $@ $(COMMON) $(BUILD)/boot-qemu.o
$(BUILD)/mach_kernel: $(BUILD)/desktop.elf pack_macho.py
	$(PYTHON) pack_macho.py $< $@
$(BUILD)/mach_kernel.qemu: $(BUILD)/desktop-qemu.elf pack_macho.py
	$(PYTHON) pack_macho.py $< $@

$(BUILD)/host-bootargs.o: bootargs.c bootargs.h | $(BUILD)
	$(HOST_CC) -O2 -Wall -Wextra -Werror -c $< -o $@
$(BUILD)/host-console.o: console.c console.h | $(BUILD)
	$(HOST_CC) -O2 -Wall -Wextra -Werror -c $< -o $@
$(BUILD)/test_desktop: test_desktop.cpp desktop.cpp $(DEPS) $(BUILD)/host-bootargs.o $(BUILD)/host-console.o
	$(HOST_CXX) -std=c++17 -O2 -Wall -Wextra -Werror test_desktop.cpp desktop.cpp $(BUILD)/host-bootargs.o $(BUILD)/host-console.o -o $@
check: all $(BUILD)/test_desktop
	$(BUILD)/test_desktop
	$(PYTHON) -m unittest -v test_pack_macho.py
emulator-test: check
	$(PYTHON) test/qemu_desktop.py $(BUILD)/mach_kernel $(BUILD)/mach_kernel.qemu $(BUILD)/test_desktop
clean:
	rm -rf $(BUILD)

# Separate, explicit input research targets. Safe desktop remains unchanged.
USB_DEPS = $(DEPS) input.hpp uhci.hpp hub.hpp
USB_COMMON = $(COMMON) $(BUILD)/input.o $(BUILD)/boot-usb.o
.PHONY: input-build input-check
input-build: $(BUILD)/mach_kernel.input $(BUILD)/mach_kernel.usb-qemu
$(BUILD)/input.o: input.cpp $(USB_DEPS) | $(BUILD)
	$(CXX) $(FLAGS) $(CPPFLAGS_ATV) -c $< -o $@
$(BUILD)/uhci.o: uhci.cpp $(USB_DEPS) | $(BUILD)
	$(CXX) $(FLAGS) $(CPPFLAGS_ATV) -c $< -o $@
$(BUILD)/uhci-qemu.o: uhci.cpp $(USB_DEPS) | $(BUILD)
	$(CXX) $(FLAGS) $(CPPFLAGS_ATV) -DVEGA_USB_QEMU -c $< -o $@
$(BUILD)/boot-usb.o: boot.cpp $(USB_DEPS) | $(BUILD)
	$(CXX) $(FLAGS) $(CPPFLAGS_ATV) -DVEGA_USB_INPUT -c $< -o $@
$(BUILD)/input.elf: $(USB_COMMON) $(BUILD)/uhci.o probe.ld
	$(LD) -m elf_i386 --build-id=none -T probe.ld -o $@ $(USB_COMMON) $(BUILD)/uhci.o
$(BUILD)/usb-qemu.elf: $(USB_COMMON) $(BUILD)/uhci-qemu.o probe.ld
	$(LD) -m elf_i386 --build-id=none -T probe.ld -o $@ $(USB_COMMON) $(BUILD)/uhci-qemu.o
$(BUILD)/mach_kernel.input: $(BUILD)/input.elf pack_macho.py
	$(PYTHON) pack_macho.py $< $@
$(BUILD)/mach_kernel.usb-qemu: $(BUILD)/usb-qemu.elf pack_macho.py
	$(PYTHON) pack_macho.py $< $@
$(BUILD)/test_input: test_input.cpp input.cpp input.hpp $(DEPS) | $(BUILD)
	$(HOST_CXX) -std=c++17 -O2 -Wall -Wextra -Werror test_input.cpp input.cpp -o $@
input-check: input-build $(BUILD)/test_input
	$(BUILD)/test_input
	$(BUILD)/test_hub

.PHONY: usb-emulator-test
usb-emulator-test: check input-check
	$(PYTHON) test/qemu_usb.py $(BUILD)/mach_kernel.input $(BUILD)/mach_kernel.usb-qemu $(BUILD)/test_desktop

$(BUILD)/test_hub: test_hub.cpp hub.hpp | $(BUILD)
	$(HOST_CXX) -std=c++17 -O2 -Wall -Wextra -Werror test_hub.cpp -o $@
input-check: $(BUILD)/test_hub
