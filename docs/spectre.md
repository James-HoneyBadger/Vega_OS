# HB Spectre — experimental Vega sensing

The original sensing engine was developed on the separate hb-spectre branch. This integration targets Vega/OS 2.0 and preserves the earlier released firmware.

HB Spectre measures changes in Wi-Fi channel shape using the ESP32 CSI receiver. It measures environmental motion, not the identity, number or precise position of people or animals. Use it only in your own space with the knowledge of other occupants.

## Historical initial prototype

The following describes the original smoke-test implementation; see Enhanced experimental Vega sensing for the current commands and behavior.

- SPECTRE ROOM (or SPECTRE START): explicit two-minute normal sensitivity trial.
- SPECTRE KITTY: explicit two-minute higher sensitivity trial.
- SPECTRE SIGNAL: explicit two-minute signal analyzer trial; RSSI, sample count and channel change.
- SPECTRE STATUS: sample count, activity and calibration state.
- SPECTRE STOP: stop and discard session state.

Use a stationary board on an owned 2.4 GHz network. The prototype uses only frames from the connected AP, no promiscuous mode, raw capture storage or cloud service. It needs traffic on the link to receive CSI; no data is reported when samples are stale. Existing authenticated remote console can issue these explicit commands for headless Vega II. The stopping interval is enforced locally, including when the console disconnects. No boot-time activation. Any unrelated shell command cancels the prototype trial rather than allowing it to run inside a blocking app.

Qualification: compile and test, back up and identify Vega II, obtain flash approval, check Wi-Fi/heap before and after, test quiet and controlled cat-sized movement with a stationary board. Measure false alarms and sample gaps. Do not claim person/pet classification or reliable alarm behavior.

CYD standalone follow-up (after Vega qualification): verify exact display, touchscreen and SD pin map, reuse include/spectre.hpp, add touchscreen start/stop/calibrate, overnight Room Watch and Kitty Watch activity-bin logging to SD with clock validity, bounded time bins, no raw CSI, no device IDs, and explicit log export/delete. Test USB battery runtime and power-loss-safe logging. Security-device use is supplementary only, not a certified alarm.

## Vega II headless bench build

The standard VGA build booted and attached to Wi-Fi on Vega II at
87d38f0 (CI run 52154627106), but reported 14,924 bytes internal heap
at shell ready, below the 16 KiB Spectre trial gate. A separate
VEGA_SPECTRE_HEADLESS profile removes VGA and the normal application
suite, uses the existing saved station configuration, and accepts only
Spectre, IP and MEM commands over the physical USB UART. No network
console or automatic sensing. This is a bench firmware, not a replacement
for Vega/OS or a qualified CYD build.

## Enhanced experimental Vega sensing

The enhanced Vega implementation deliberately remains a local, opt-in,
single-link measuring instrument. It cannot identify people or pets, establish
bearing or distance, or certify an alarm. The CYD is qualified separately.

### Commands

- `SPECTRE ROOM [minutes]`: normal-sensitivity activity test.
- `SPECTRE KITTY [minutes]`: lower threshold, not species recognition.
- `SPECTRE SIGNAL [minutes]`: signal analysis without motion declarations.
- `SPECTRE STATUS`: latest activity score, adaptive-to-calibration threshold,
  RSSI and accepted sample count; stale readings are explicitly flagged.
- `SPECTRE QUALITY`: received/accepted frames, queue loss, coalescing, malformed
  and stale samples, weak RSSI count, calibration progress, median, median
  absolute deviation (MAD), channel, gap episodes and duration after detection.
- `SPECTRE REPORT`: retained summary, stop reason, calibrated and motion
  counts, motion episodes, peak and RSSI range.
- `SPECTRE HISTORY`: CSV summary by elapsed minute (up to 60 bins), including
  empty bins. Capture through the authorized console if desired; RAM only.
- `SPECTRE CALIBRATE`: deliberately restart quiet calibration while active.
- `SPECTRE STOP`: stop sensing and keep the last report in RAM.
- `SPECTRE CLEAR`: discard the report when stopped.

Duration defaults to two minutes; explicit range is 1–60 minutes. The detector
uses 40 successive channel differences, median/MAD noise estimation, distinct
Room/Kitty thresholds and two-sample activation/three-sample quiet release
hysteresis. These are experimental parameters, not accuracy guarantees. A
sustained sampling gap invalidates the baseline; motion readings are suppressed
until recalibration. Keep the scene still during calibration. The signal mode
reports channel variation without classifying motion.

The active session sends one small ICMP echo per second to the associated
station's local gateway to encourage CSI sampling. It stops on expiry, user stop
or AP/channel change, and starts nothing at boot. A 24 KiB internal free-memory
gate protects the ESP32 ping and CSI tasks. This means the headless profile
remains the physical sensing target until standard VGA heap is improved.
No packet payloads, raw CSI history, AP identifiers or network credentials are
included in reports. The last report is volatile and bounded to 60 minute bins.
Gap duration is measured from the time a gap is detected, not the time a frame
might have been missed.

### Acceptance

Host tests exercise gain-normalized input, outlier-resistant calibration,
sensitivity thresholds, hysteresis, gap/episode accounting and bounded history.
Build both the experimental headless image and standard Vega image; verify the
exact headless artifact on Vega II only after CI succeeds. Hardware acceptance
still requires quiet/motion trials, reconnect/gap behavior, measured sample rate,
quality report and history, clean stop and no sustained internal heap loss.
Controlled pet-sized movement and multi-node zone mapping are future
experiments; no localization is implied by a single Wi-Fi link.


## Vega/OS 2.0 desktop diagnostics

Burrows offers a local HB Spectre menu, with passive beacon survey, Room,
Kitty, Signal, status, quality, report, history and stop. SPECTRE SURVEY
uses the driver passive scan (no probe requests); Wi-Fi must already be
on. It displays bounded counts by channel, OPEN/WEP advertisement counts,
strongest observed RSSI and a count bar. Only up to 32 records are examined;
the table says when partial. AP counts are not spectrum power, interference
or airtime utilization. ESP32 covers 2.4 GHz only. Driver results are held
temporarily in PSRAM; no identities, addresses, payloads or credentials are
printed or logged. Use only in an authorized environment.

The optional BLE lab profile offers fixed five-second passive scanning and
anonymous RSSI range; the BLE stack retains its existing memory gate. It is
not enabled in the standard profile. There is no beacon injection, active
disconnect, BLE flood, capture export, password collection or remote launch.

PORKCHOP by 0ct0sec (https://github.com/0ct0sec/M5PORKCHOP, MIT) inspired the
passive discovery and signal-summary concept. The code here is independently
implemented against Vega's existing ESP-IDF interfaces; no upstream source or
artwork was copied. GPS plotting and opt-in anonymized SD history are pending
hardware and filesystem qualification.

The standard VGA firmware may still refuse CSI/ BLE for low heap; it is not
a failure to bypass. The headless USB profile remains a separate bench build.
Before any flash, qualify standard and headless images, check internal/DMA
heap before and after, confirm Wi-Fi remains associated, verify the passive
survey against a controlled AP environment, verify empty/partial surveys and
CSI stop/expiry. No physical results are claimed for this integration.


### BLE profile build qualification

On ESP-IDF 6.1, the original ESP32 SDK forces its host privacy helper on
even when connection-capable NimBLE roles are disabled. For this optional
lab profile, central support is compiled to retain the required SMP crypto
helper and privacy implementation. Vega still exposes only fixed-duration
passive scanning; it does not call connection, pairing, advertising or
GATT functions. Size optimization is selected only in this optional profile
to fit instruction RAM. The normal firmware profile is not changed.

Use the explicit spectre-ble CI dispatch; it produces a separately named
lab firmware artifact, not a fresh-install image. Keep the 96 KiB internal,
48 KiB DMA and 16 KiB largest-block startup guards. Compilation success
does not prove that Vega II has enough live heap to enable BLE; a refusal is
a valid safe result. During hardware acceptance, confirm no advertising or
connections, report count and RSSI range, scan timeout/stop and reboot recovery.
