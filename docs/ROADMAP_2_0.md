# Vega/OS 2.0 — a complete little standalone computer

Development branch `development/2.0`, for the existing LILYGO TTGO VGA32 V1.4.
This supersedes the proposed 1.2 increment; the released 1.1.0 and Vega I are
preserved. This is not the separate next-generation Vega2/OS hardware plan.

## First increment (implemented in source; hardware acceptance pending)

- Four pages (24 tiles) in Burrows, readable on the classic VGA viewport.
  Every existing native application and read-only system utility is reachable.
  Enter/1–6, Tab/WASD, P/N, and mouse select/launch; Esc returns to the shell.
  Argument prompts and a local PILOT session return safely to the launcher.
- Clock shows UTC when configured and actual uptime, without pretending the
  board has a battery-backed RTC. Contacts: 24 records, add/find/list, CSV
  save-as/load with staged parsing. Spreadsheet: A1:F8, signed integers,
  dynamic single-operation formulas and references, grid/list and CSV source.
  Formula errors/cycles/depth/overflow are reported, not executed as scripts.
- Communications page: Link center with physical USB pairing and TLS remote
  status/enable/disable; Wi-Fi setup, network status, DNS, TCP port check,
  local-only outgoing TCP text terminal. Existing host TLS console and
  bounded SD file transfers remain available. No credentials or open default
  listener in the install kit; plaintext terminal is same-LAN and not for secrets.
- Application-only upgrade, full blank-board 4 MiB factory image, and 128 MiB
  MBR/FAT32 system-card image with examples, host tools, guides and checksums.
  Existing firmware and data cards must not be overwritten indiscriminately.
  All native applications live in flash, not in third-party SD packages.

## Second increment (source implementation; CI and physical acceptance pending)

- Burrows now offers 32 tiles across six pages. Workshop: graphical DATA
  browser, text editor, key/value records, BMP viewer, WAV player, and theme
  selection. Games: original Snake and Mines, in addition to Reversi.
- Editor supports 64 lines of 95 characters; Records supports 32 key/value
  entries. Both use staged loads and exclusive save-as; no existing file is
  silently replaced. Browser lists up to 64 DATA files and copies up to 64 KiB.
- BMP supports uncompressed 24-bit up to 320x240, restricted to the VGA palette.
  WAV supports mono 8-bit PCM at 8/11.025/16 kHz up to 1 MiB, with an internal
  heap guard, stop and volume. Playback quality requires board acceptance.
- Desktop peer demo tool supports an opt-in, single-session bounded text
  echo over TCP from Mac/Linux/Windows with Python 3. No remote shell or
  file access; loopback by default, explicit private-LAN bind for Vega.
- CI kit packaging now excludes hidden dependency metadata from its manifest
  to match GitHub artifact upload behavior. The earlier image payloads were
  verified, but its hidden .component_hash was omitted by artifact upload.

## HB Mesh (first source increment; hardware acceptance pending)

- Native Burrows and shell client for an external Wi-Fi Meshtastic radio on the trusted local subnet: direct/channel text, bounded node directory, sync, heartbeat and disconnect. No new listener or radio reconfiguration.
- Host protocol tests and firmware CI required; physical Vega II qualification needs a compatible radio and explicit flashing approval. See [HB Mesh](HB_MESH.md). Graphical conversations, opt-in history, telemetry, plotting, HB Link and verified UART remain follow-up work.

## Remaining development priorities

| Area | 2.0 work | Acceptance |
| --- | --- | --- |
| Desktop | Graphical file manager, keyboard/mouse settings, optional desktop auto-start without breaking headless access, consistent menu and app exit | Every tile works, menu/page and return paths usable, shell accessible |
| Productivity | Full Notes/editor (open/edit/save-as, safe replacement), expanded calculator, date/time setup and alarms, contacts editing, worksheet improvements, bounded local records/database | Real data round-trips and explicit confirmation for destructive operations |
| Programming | Native HB BASIC using owner project source, source editor, local files, bounded interpreter and graphics bindings | Conformance and actual local programs on VGA32, PILOT parity preserved |
| Graphics | Paint SD persistence and brushes; TesseraGrid save/load; BMP viewer with bounded decoding | Corrupt files reject without modifying active data, memory checked |
| Audio | WAV/PCM playback from SD, play/stop and volume with existing board pins | Supported formats play without VGA/input instability |
| Games | Original Snake-style and Mines-style games in addition to Reversi and TesseraGrid | Local controls, restart/exit, achievable RAM and display bounds |
| Communications | Host kit for Mac/Linux/Windows where supported, authenticated LAN transfers, HB Link worker integration, explicit peer utilities; serial terminal only on confirmed safe hardware interface | Peer-to-peer demo, reconnect and transfer integrity, no unauthenticated default services |
| Distribution | One install kit with independently verified images, embedded apps, samples, guide, recovery procedure, and startup/demo path | Fresh compatible board setup, app-only upgrade preserves data, physical tests on Vega II only after approval |

Use one foreground application at a time; keep storage bounded, use PSRAM
for application data, preserve the existing partition layout, and test internal
heap/DMA and networking under VGA load. No fake launcher entries or unimplemented
apps labeled complete. No store publishing until the case is qualified.
