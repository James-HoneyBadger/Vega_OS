# HB Mesh (Vega/OS 2.0)

HB Mesh is a native, foreground Meshtastic client for Vega. The VGA32 has no
onboard LoRa transceiver; it connects to a separate Wi-Fi-capable Meshtastic
node via the standard TCP API on the same trusted LAN. There is no internet
dependency, new Vega listener, or radio firmware modification. This is the
first source implementation, not a qualified hardware release.

## Try it

1. Configure a compatible radio for the correct operating region, approved
   channels and trusted Wi-Fi using its standard client. Connect Vega to the
   same LAN.
2. Select HB Mesh from Burrows and enter the radio's IPv4 address, or type
   `MESH 192.168.1.45` at the local shell (replace the example address).
3. Wait for Radio synchronized. The directory shows up to 24 nodes.
4. Enter text to submit to the currently selected destination and channel.
   The status confirms the socket write, not RF delivery. Esc disconnects.

Commands:

- `/nodes`: list discovered node IDs and names.
- `/to !12345678`: select a direct destination by node ID.
- `/all`: select channel broadcast (default).
- `/ch 0` through `/ch 7`: select a configured channel index.
- `/help`: show local commands.

Text entry is limited to 160 printable ASCII characters. Incoming unsupported
characters appear as dots instead of being interpreted as terminal controls.
The directory is session-local. The radio's configured channels and policies
determine RF transmissions; verify the channel before sending.

TCP port 4403 is plaintext and does not authenticate the radio. Use only a
trusted same-subnet network; do not expose the port to the internet or send
secrets. Direct messaging is not a promise of encrypted or private delivery.
HB Mesh does not provision radios, alter channels or automatically log
conversations. The remote shell cannot launch it.

## Qualification

The bounded C++ codec implements the standard four-byte streaming header
(512-byte payload limit), configuration nonce, decoded text packets, node
directory, heartbeat and disconnect. Firmware uses a nonblocking socket
with finite connection, sync and write deadlines and a PSRAM node directory.

Upstream references:
- https://meshtastic.org/docs/development/device/client-api/
- https://github.com/meshtastic/protobufs/blob/master/meshtastic/mesh.proto

Host tests cover invalid frame lengths, exact wire bytes, malformed protobuf,
node names, non-text packet rejection and terminal control sanitization.
On 2026-12-27 the portable host suite (make HOST_OS=Linux test) passed on
Mac Studio; the full native Mac target encountered a Keychain-helper Swift
compile error. Firmware CI and actual RF interoperability remain unverified.

Physical acceptance (Vega II only, after explicit flash approval):
- Test against a Wi-Fi-capable Meshtastic node and a second independent node:
  broadcast, direct messages, configured channels, reception, reconnect,
  radio restart, directory capacity and VGA/keyboard responsiveness.
- Measure internal heap, DMA and PSRAM under Wi-Fi activity.
- Confirm HB Link and desktop apps retain normal behavior.
- UART is follow-up work only after confirming board revision, pins, voltage
  and conflicts with VGA, PS/2, SD, debug and boot signals.

Next increments: graphical conversation and node view, opt-in SD history,
signal/hop/battery readouts, location plotting where deliberately shared,
and HB Link integration without automatic bridging. Radio setup remains
with the official client until separately qualified.
