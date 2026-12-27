# Vega/OS roadmap

Vega/OS is a standalone personal computer based on the TTGO VGA32. Boot without an SD card, preserve the green terminal, keep essential applications in flash, and use SD for user files. No host computer is required for ordinary operation.

| Milestone | Scope | Qualification |
|---|---|---|
| 0.1 | VGA shell, keyboard, SD, TesseraGrid | Shell, SD, TesseraGrid native graphics and simulation verified on physical VGA32 |
| 0.2 | Wi-Fi station, system control, memory diagnostics | 8 MiB PSRAM detected, 4 MiB mapped, 3 MiB stress test passed; Wi-Fi station and persistent TLS remote connection tested |
| 0.3 | Native application suite, PS/2 mouse, audio, control panel | Measure VGA/DMA heap and safe speaker output; no pin changes without board review |
| 0.4 | HB BASIC and local files | Firmware interpreter with SD source, bounded memory and graphics/sound bindings |
| 0.5 | Burrows desktop | Mouse-driven applications, shared display and input ownership |
| 0.6 | HB Link and SDK | Versioned protocol, authenticated services, Time Warp Studio integration |
| 0.7 | Bluetooth | Separate feature gate for Classic/BLE; memory and radio coexistence tests |
| 1.0 | Standalone system | Recovery, regression tests, reproducible builds, documented hardware limits |

Networking is off by default. No public control listeners or passwords in source, logs or SD files. Wi-Fi keys are entered without echo and saved in unencrypted NVS for station reconnect. The remote credential is separate and persists in NVS after explicit physical pairing; the Mac stores its copy in Keychain. Neither Wi-Fi nor remote credentials are encrypted at rest on Vega. WEP is explicitly opt-in for isolated legacy networks. Bluetooth, audio and other optional services must be independently enabled and measured.

See [application suite and architecture](applications.md) for the native tools and longer-term productivity and desktop scope.

Track internal/DMA heap, largest free blocks, flash size, frame rate and stability for each milestone. Prefer cooperative application lifecycles and measured capabilities to claims of general multitasking. Keep research prototypes separate from the stable system.

## After first light

- 0.2: qualify HIMEM separately from mapped PSRAM; measure both cores,
  internal/DMA heap, banked throughput and Wi-Fi. Consider a volatile RAM
  disk only after bank isolation and repeated tests pass.
- 0.3: finish mouse, audio, and existing app qualification. Add a bounded
  editor with safe file replacement and an image viewer.
- 0.4: HB BASIC with an on-device editor, graphics and local files. Explore
  a portable bytecode format separately from native firmware.
- 0.5: Burrows desktop: focus, clipping, menus, file manager and clipboard.
  Keep the original green shell. Start with one foreground app.
- 0.6: versioned SDK, validated SD application packages and HB Link
  graphics/input services; integrate with Time Warp Studio.
- 0.7: investigate Bluetooth and multimedia, independently gated.
- 0.8: expand local productivity tools (spreadsheet, records, planner,
  terminal) and game SDK (tiles, sprites, audio); explore original arcade
  games, including a space shooter and Reversi.
- 0.9: measure throughput, stability, image size and resource budgets.
- 1.0: recovery and reproducible standalone release.

Build in small steps; do not trade the working VGA console for unqualified
features. Native code loading, general multitasking, and full web/email
clients are research items, not release promises.

## Burrows desktop

Burrows is the name of the planned Vega/OS graphical desktop, shared in spirit with Mellivora/OS. The native Unix-like shell remains available independently. First milestones: PS/2 mouse qualification, pointer, launcher, then window and application lifecycle management.

## Remote console

The Mac remote console uses persistent TLS pairing and shares the physical foreground application lifecycle, with authenticated requests and application state previews. USB pairing and reboot reconnection have passed hardware tests. See [remote console](remote.md). Single-client recovery and file transfers are next.

## Vega/OS 1.x hardware qualification

The Vega/OS 1.0 release was qualified on reference TTGO VGA32 hardware. Standard and optional diagnostic
firmware are build profiles for that board.
Preserve a verified recovery image on the Mac Studio, and do not flash
without authorization. Keep the stable system standalone.

The [1.0 qualification checklist](QUALIFICATION_1_0.md) defines the practical
release gates. HB BASIC, expanded application suites, Bluetooth and SDK work
are optional future enhancements, not prerequisites for 1.0.

[Diagnostic profile](diagnostics.md).

## Experimental hardware and sensing targets (after 1.0)

Keep the physically qualified VGA32 1.0.0 artifact and main branch unchanged.

| Target | Scope | Gate |
|---|---|---|
| Vega II / HB Spectre | Shared ESP32 CSI engine; Room Watch, Kitty Watch and Signal Analyzer | Firmware CI, verified recovery image, physical Wi-Fi/heap tests and repeatable controlled-motion trials |
| Standalone HB Spectre / CYD | 320 x 240 touchscreen, calibration and controls; overnight SD activity bins, including explicit stops and log recovery | Vega II prototype qualified first; exact CYD board variant and SD/display/touch pinout verified; bench and battery tests |
| Vega Mini / Cardputer ADV (K132-ADV) | ESP32-S3 handheld Vega/OS target; LCD, keyboard, SD, battery, audio; shared shell, HB PILOT and TesseraGrid; HB Spectre mobile edition | Separate ESP32-S3 board profile and build; no assumption of external PSRAM; staged boot, input, storage, display, app and battery qualification |

HB Spectre is opt-in, local-first and for authorized spaces. Its activity
readings cannot establish identity, pet species or exact location; it is
not a certified security alarm. No raw CSI capture or cloud dependency.
The CYD edition is standalone, not a full Vega/OS port. Vega Mini is a
future hardware target, not an announced release. No existing golden
release is changed by this roadmap.

### Vega Mini optional radio and positioning expansion

Target the M5Stack Cap LoRa 1262 (U214), with SX1262 SPI radio and
ATGM336H UART GNSS receiver, after the base Cardputer ADV target passes
hardware qualification. Keep both drivers optional and detect absence
without breaking normal boot. Follow the vendor pin map and power down
before connecting or disconnecting the expansion.

- Provide a small GNSS status, fix-quality, coordinates and UTC interface,
  local waypoints and consent-based user-controlled track logging to SD.
- Add a region-configured LoRa packet driver (US 915 MHz plan for the lab),
  bounded queues, air-time limits, retry/backoff, and authenticated/encrypted
  HB Link messages; no remote shell or public listener by default.
- Explore opt-in offline messaging and local sensor alerts between owned
  devices. Treat Meshtastic integration as an interoperability experiment,
  not a promise of compatibility. Location sharing is off by default.
- Qualify GNSS outdoors, packet integrity and reconnect on two owned
  endpoints, Wi-Fi coexistence, flash/RAM, antenna, current draw and real
  battery runtime. The range is a measured result, not a fixed guarantee.

Reference: https://docs.m5stack.com/en/cap/Cap_LoRa-1262
