# HB Mesh (Vega/OS 2.0)

HB Mesh is a native, foreground Meshtastic client for Vega. The VGA32 has no
onboard LoRa transceiver; it connects to a separate Wi-Fi-capable Meshtastic
node via the standard TCP API on the same trusted LAN. There is no internet
dependency, new Vega listener, or radio firmware modification. This is the
development implementation, not a qualified hardware release.

## Try it

1. Configure a compatible radio for the correct operating region, approved
   channels and trusted Wi-Fi using its standard client. Connect Vega to the
   same LAN.
2. Select HB Mesh from Burrows and enter the radio's IPv4 address, or type
   `MESH 192.168.1.45` at the local shell (replace the example address).
3. Wait for Radio synchronized. The directory shows up to 24 node/channel pairs.
4. Enter text to submit to the currently selected destination and channel.
   The status confirms the socket write, not RF delivery. Esc disconnects.

Commands:

- `/nodes`: list discovered node IDs and names.
- `/to !12345678`: select a direct destination by node ID.
- `/all`: select channel broadcast (default).
- `/ch 0` through `/ch 7`: select a configured channel index.
- `/status`: inspect last reported receive signal, hops, battery, voltage,
  utilization, airtime, uptime and radio timestamp on the selected channel.
- `/telemetry`: inspect shared temperature, humidity and pressure.
- `/map`: show a north-up relative plot of positions already shared to the
  attached radio on the selected channel. No inferred position, distance,
  location request, coordinates on screen or disk history.
- `/help`: show local commands.

Text entry is limited to 160 printable ASCII characters. Incoming unsupported
characters appear as dots instead of being interpreted as terminal controls.
The directory and last reported samples are session-local. Missing metrics are not invented; displayed values may be stale. The radio's configured channels and policies
determine RF transmissions; verify the channel before sending.

TCP port 4403 is plaintext and does not authenticate the radio. Use only a
trusted same-subnet network; do not expose the port to the internet or send
secrets. Direct messaging is not a promise of encrypted or private delivery.
HB Mesh does not provision radios, alter channels or automatically log
conversations. The remote shell cannot launch it.

## Qualification

The bounded C++ codec implements the standard four-byte streaming header
(512-byte payload limit), configuration nonce, decoded text, node information, explicitly shared positions, device and environment telemetry, node/channel directory, heartbeat and disconnect. Firmware uses a nonblocking socket
with finite connection, sync and write deadlines and a PSRAM node directory.

Upstream references:
- https://meshtastic.org/docs/development/device/client-api/
- https://github.com/meshtastic/protobufs/blob/master/meshtastic/mesh.proto
- https://github.com/meshtastic/protobufs/blob/master/meshtastic/telemetry.proto
- https://github.com/meshtastic/protobufs/blob/master/meshtastic/portnums.proto

Host tests cover invalid frame lengths, exact wire bytes, malformed protobuf, node names, unsupported packet rejection, terminal control sanitization, signed coordinates, invalid/missing positions, RSSI, battery, finite metric checks and partial sample updates. Field numbers are from upstream mesh.proto, portnums.proto and telemetry.proto.
On 2026-12-27 the portable host suite (make HOST_OS=Linux test) passed on
Mac Studio; the full native Mac target encountered a Keychain-helper Swift
compile error. The initial client passed firmware CI (run 52221066158); expanded telemetry codec unit tests and the portable host suite passed on 2026-12-27; expanded firmware CI is pending. Actual RF interoperability remains unverified.

Physical acceptance (Vega II only, after explicit flash approval):
- Test against a Wi-Fi-capable Meshtastic node and a second independent node:
  broadcast, direct messages, configured channels, reception, reconnect,
  radio restart, directory capacity and VGA/keyboard responsiveness.
- Measure internal heap, DMA and PSRAM under Wi-Fi activity.
- Confirm HB Link and desktop apps retain normal behavior.
- UART is follow-up work only after confirming board revision, pins, voltage
  and conflicts with VGA, PS/2, SD, debug and boot signals.

## Scope and hardware
Use two Wi-Fi-capable US915 Meshtastic radios (e.g. Heltec WiFi LoRa 32 V3)
with matching antennas and USB-C data/power. Configure the correct region
and a unique private channel key in the official Meshtastic client. Connect
Vega and one radio to a private local Wi-Fi network; the other radio may be
out of Wi-Fi range and still exchange LoRa messages. Wi-Fi between Vega and
its radio must remain available even when there is no internet. An isolated
local access point can serve this role; direct UART needs pin validation.

The radio performs channel encryption, mesh relaying, RF transmissions and
sensor publication; HB Mesh is a client, not a replacement mesh router.
Use standard text messages for small user-directed IoT exchanges; do not
enable arbitrary hardware control, automatic forwarding or internet bridges.
Offline messaging may supplement emergency communication but is not a
guaranteed emergency service. Two radios test point-to-point; a third radio
is needed to demonstrate an actual multi-hop path. GPS functionality needs
a node providing position data, and sensor displays need a node sharing
compatible telemetry. Bare Heltec V3 boards need external sensors or a
configured sharing client for these tests.

Physical additions to qualification: compare signal, hop, battery and
sensor readings with official client, verify map orientation and overlap,
unknown/missing inputs, per-channel samples, and session-only retention.
Graphical dashboard, delivery acknowledgments, opt-in history and verified
direct UART are separate increments; do not claim they are complete.
