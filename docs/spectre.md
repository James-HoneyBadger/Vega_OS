# HB Spectre — experimental Vega II prototype

This is a separate personal Vega/OS development branch. It does not alter the 1.0.0 release.

HB Spectre measures changes in Wi-Fi channel shape using the ESP32 CSI receiver. It measures environmental motion, not the identity, number or precise position of people or animals. Use it only in your own space with the knowledge of other occupants.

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
