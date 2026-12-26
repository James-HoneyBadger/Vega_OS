# Apple TV USB/IR input research

The working safe-halt desktop stays the default build. The input image
is an explicitly selected second physical milestone, not the first
hardware boot attempt.

## Build and verify

```sh
make -C Experiment/AppleTV1/boot clean check input-check
make -C Experiment/AppleTV1/boot emulator-test usb-emulator-test
```

| File in boot/build | Purpose |
| --- | --- |
| mach_kernel | HDMI-only, no port I/O, halt |
| mach_kernel.qemu | Synthetic PC PS/2 keyboard test only |
| mach_kernel.input | Gated ICH7 UHCI physical-target research |
| mach_kernel.usb-qemu | Synthetic PIIX3/PIIX4 UHCI USB HID test only |

Do not put either QEMU image on physical media.

## Input behavior

- A boot-protocol USB keyboard (direct or through one supported hub): arrows select, Enter
  opens, Escape returns; Space steps Life, R resets.
- Boot-protocol USB mouse: relative movement moves launcher selection;
  left button opens, right button returns. No graphical pointer yet.
- Recognized Apple IR USB receiver IDs (05ac:8240/8241/8242/8243/1440):
  arrows navigate, Menu returns, Play opens/steps, Select opens.
  The first valid press chooses the remote ID for the current session.
  Reject malformed reports, unrelated remote IDs, expired prefixes and
  stale repeats; repeat only arrows, rate-limited. No persistent pairing
  or vendor-specific configuration commands.

IR reports have passed host fixtures, **not a receiver hardware test**.
The real unit's USB topology, receiver descriptor, HID output and
firmware handoff must still be observed. Full/low-speed devices attached
directly to UHCI root ports or behind a single supported full-speed hub.
No nested hubs, EHCI ownership/routing, high-speed devices, storage,
arbitrary HID report-descriptor interpretation,
USB audio, or network support. Composite devices with non-HID or
alternate-setting interfaces are rejected.

## Bounded host controller research

- Physical build selects only Intel ICH7 UHCI functions 00:1d.0–3 with
  matching PCI vendor/device/class and assigned I/O BAR. Emulator build
  separately permits PIIX3/PIIX4. Refuse enabled legacy SMI bits and
  suspicious BARs; no bus rescans or BAR reassignment on the hardware path.
- Require paging disabled, a loader-owned EFI memory descriptor enclosing
  the entire image, valid memory map and nonoverlapping boot arguments
  and map. All DMA frame lists, queue heads, transfer descriptors and
  packet buffers are aligned and file-backed inside the loaded image.
  This is a conservative gate: a real firmware map split into multiple
  descriptors may cause a safe refusal. It cannot prove actual physical
  DMA mapping before hardware observation.
- Disable bus mastering during setup; mask UHCI interrupts; schedule one
  bounded transaction per controller. Unlink and wait two frames before
  recycling buffers. Disable bus mastering on frame-clock/fatal errors.
  Only descriptor reads, volatile address assignment, hub/HID
  configuration, bounded standard hub-class port requests, boot protocol
  and interrupt IN. No bulk or mass-storage/SCSI commands.
- Display counts for controllers, keyboards, mice, IR receivers and hubs. A
  zero controller count or rejected DMA gate halts. No supported HID
  yields a passive poll for direct attach. USB and IR use the same
  Burrows key model and actual TesseraGrid engine.

## Full-speed hub support

- One hub tier, up to eight downstream ports per root port. Hubs are
  selected only by a valid hub-class descriptor, one alt-0 interrupt
  IN interface, full-speed protocol, and bounded hub descriptor. Both
  full and legacy compact power-control-mask lengths are recognized.
- Read hub/port status, power ports as declared by the hub, wait for
  power-good, debounce and reset one port at a time. Root and child
  addresses are fixed and disjoint (1–2, 3–18 per controller).
  Failed/unsupported children are disabled before another address-zero
  operation. The change bitmap handles disconnect and reattach,
  including port 8 in the second byte.
- Over-current, local power failure, malformed status or unsafe
  isolation failure disengages the hub/root port; do not blindly retry.
  USB storage and nested hubs are not configured, even behind a hub.
- The driver is active **after** the firmware hands off to Vega. It does
  not imply Apple's firmware will boot from a USB stick behind a hub.
  A directly attached recovery stick remains the first-light path.
  If a powered hub is recognized by the firmware/companion controller,
  its keyboard, mouse and known IR HID devices can share the port.
  Physical ICH7, actual hub electrical behavior and the Apple TV's
  possibly integrated hub topology remain unqualified.

## Physical boot gate

The stock internal installation must be backed up and the actual
disposable recovery medium verified before boot. Preserve the existing
recovery partition, loader, original recovery kernel and disabled
recovery scripts outside the experiment. The prepared source for local
staging contains the owner's existing loader and dummy extension;
those private Apple binaries are not part of this repository.

First use **mach_kernel** in a reviewed disposable recovery partition,
with the compatible local boot.efi and plist that names mach_kernel.
Do not boot either emulator variant, write raw disks, format the
internal disk, or select a stock restore/erase option. Power off, remove
the test medium and verify the original installation still boots.

Only after the actual HDMI desktop and firmware contract are observed,
try **mach_kernel.input** on the disposable medium. Record exact build
hash, on-screen UHCI/HID counts, keyboard/mouse/remote events and normal
stock reboot. Test direct external HID attachment first, then a single
externally powered USB 1.1-compatible hub and its keyboard/mouse.
If firmware cannot boot via a hub, first separately qualify direct
boot and the post-handoff removable-stick/hub swap. The single service
port and possible integrated hub/companion routing remain physical
risks. No blind EHCI MMIO or routing changes.

## Protocol references

- [Intel UHCI Revision 1.1 specification](https://stuff.mit.edu/afs/sipb/contrib/doc/specs/protocol/usb/UHCI11D.PDF)
- [USB 2.0 specification (hub class and port requests, chapter 11)](https://www.usb.org/document-library/usb-20-specification)
- [USB HID 1.11 class specification](https://www.usb.org/sites/default/files/hid1_11.pdf)
- [Linux Apple IR HID driver, protocol reference](https://github.com/torvalds/linux/blob/master/drivers/hid/hid-appleir.c)

See [lab notes](../../docs/lab-notes.md) for measured results.
