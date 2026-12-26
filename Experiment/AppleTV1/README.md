# Vega/OS SuperDeluxe — Apple TV 1

An experimental native IA-32 edition of Vega/OS for the original Apple TV
(A1218 / AppleTV1,1). This is not an ESP32 firmware, an application running
under Apple TV OS, or a complete port of Vega's existing drivers.

![SuperDeluxe desktop at 720p, framebuffer readback from synthetic QEMU boot](desktop-720.png)

## First milestone

- Static i386 Mach-O entry using the Mellivora Apple TV boot-argument ABI.
- HDMI framebuffer desktop with a light green Vega theme, overscan margins,
  the existing Burrows application roster and native TesseraGrid engine.
- Interactive launcher, read-only Resources page and TesseraGrid (step/reset)
  in a separate emulator-only keyboard build. Other applications are marked
  pending rather than pretending to work.
- The default physical-target build draws the desktop and halts. A distinct
  experimental input build adds narrowly gated UHCI boot-HID, single-tier
  USB hub support and Apple IR report handling. See [input bring-up](INPUT.md) for test scope and limits.
  No GPU mode setting, general RAM allocator, ATA/USB disk driver, network
  or firmware calls.

## Build

From the repository root, on x86 Linux with GNU GCC/G++, binutils, Python 3
and Make (no 32-bit hosted C++ library or ESP-IDF required):

```sh
make -C Experiment/AppleTV1/boot clean check
make -C Experiment/AppleTV1/boot emulator-test
```

`boot/build/mach_kernel` is the physical-target research image (only a
validated framebuffer write, followed by safe halt). `mach_kernel.qemu`
uses legacy PC PS/2 input exclusively for synthetic QEMU testing. Never
put the QEMU variant on Apple TV media. Neither file is an installer,
generic EFI application, or BIOS boot sector. No proprietary Apple
software is included.

The optional input builds and their separate QEMU USB HID tests are
[documented here](INPUT.md).

The QEMU harness places the Mach-O and synthetic EAX boot arguments in
guest RAM, boots without storage/network, compares the guest framebuffer
including pitch padding against host test frames, and sends keys to the
emulator-only launcher. It is not NVIDIA GPU or Apple firmware emulation.

## Actual hardware gate

The real EFI handoff, framebuffer address/aperture and color order are
not qualified. The parser checks ranges and geometry but cannot establish
the actual MMIO mapping. First qualify the existing Mellivora HDMI probe
on removable media, with a verified original-installation backup, before
trying this physical-target image. No original disk writes, formatting,
or firmware updates are authorized by this experiment. Do not copy the
image to a raw disk; separately review the device owner's compatible
boot.efi and recovery media arrangement before asking for boot approval.

## SuperDeluxe roadmap

1. Confirm 720p/480p HDMI on the actual unit and record first light.
2. Qualify the experimental USB/IR and full-speed hub build on the actual
   unit; investigate EHCI routing separately if needed.
3. Reuse Vega's portable application logic: HB PILOT, HB BASIC, TesseraGrid,
   Paint, Reversi, shell and file manager. Implement a larger desktop
   windowing model rather than assuming ESP32 peripherals carry over.
4. Add a bounded RAM allocator, timer and interrupt handling, filesystem
   support only on disposable media, then Ethernet with remote access
   disabled by default. Audio and original disk support come later.

## Provenance

Vega's `main/burrows_session.hpp` and `apps/tesseragrid/engine.h` are
compiled directly, with no duplicated engine. Existing MIT notices for
TesseraGrid and GPL-3.0-only Vega code remain in effect.

The boot argument parser, entry, linker script, Mach-O packer, diagnostic
glyphs and synthetic firmware harness are reused/adapted from the
[GPL-3.0-only Mellivora Apple TV research branch at f6afc77](https://github.com/HoneyBadgerUniverseLLC/Mellivora_OS/tree/f6afc77138304d217b8b3e67f33ecd4e5b467a36/Experiment/AppleTV1/boot).
The console copy exposes its existing glyph lookup to the desktop.
No Apple headers, firmware, OS binaries or backups are copied.

See the Apple TV entry in [lab notes](../../docs/lab-notes.md) for actual
qualification. The standard ESP32 target remains unchanged.
