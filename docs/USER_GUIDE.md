# Vega/OS User Guide

Vega/OS is a small experimental standalone computer based on a LILYGO
TTGO VGA32 V1.4. With a VGA monitor and PS/2 keyboard, it is intended
for simple files, calculations, programming, graphics and games.
The Vega/OS 1.1 standard functional candidate has been verified on reference VGA32 hardware (Vega II).
See the lab notes for exact firmware evidence and remaining limitations.

## Get started safely

Use the exact verified VGA32 V1.4 board, suitable power/data cable,
VGA monitor, PS/2 keyboard and a spare FAT32 SD card. Connect video
and input while powered off. There is no automatic installer; use the verified firmware archive and
follow its installation and backup guidance.
If you already have a known-working Vega image, use it; otherwise
read [hardware and recovery](hardware.md) and the [technical guide](TECHNICAL_GUIDE.md)
before building, backing up or considering a flash. Do not erase the
original firmware or connect unfamiliar pins.

The prompt is `vega:/DATA$` in the newer native shell. Type a command
and press Enter. Commands are case-insensitive; filenames and arguments
retain case. Start with:

    HELP
    VER
    SYS
    MEM
    APPS

These show the available commands, build, device, memory and apps.
Earlier builds may not include every command. For an offline first session
you do not need Wi-Fi.

## Make a few useful things

| Task | Try |
| --- | --- |
| Calculate | CALC 12*34 |
| Print a calendar | CALENDAR 2026 12 (substitute your year/month) |
| Create a short note | NOTES IDEAS.TXT |
| List and view files | FILES, VIEW IDEAS.TXT |
| Draw a sketch | PAINT |
| Explore cellular automata | TESSERA |
| Two-player game | REVERSI |
| Try a small programming language | PILOT |
| Menu-driven launcher | BURROWS or STARTX |

For a note, use a new 8.3 filename, type your text, Enter starts a new
line, Ctrl+S saves and returns, Esc cancels. Notes is a create-only
scratchpad, not a full editor: Backspace only edits the current line.
It needs a mounted FAT card and external memory. A failed write can
leave an incomplete new file. Read it with VIEW IDEAS.TXT; the viewer
shows a bounded preview. Existing files are never intentionally replaced.

## Organize files

The native shell sees the card's /VEGA directory as its root. /DATA is
the writable user area. Prepare a spare card with the host preparation
tool described in the README; never select a valuable disk. With data
storage mounted, try:

    pwd
    ls -l
    cd /DATA
    mkdir PRACTICE
    cd PRACTICE
    write HELLO.TXT Hello Vega
    cat HELLO.TXT
    cp HELLO.TXT COPY.TXT
    ls

Choose new names if already present. Use cat for text, grep to search,
wc to count, and head/tail for selected lines. File operations are
bounded and cannot overwrite another file; writes are restricted to
/DATA. Keep copies on another computer, not merely the card. Save and
exit apps; wait until writes are finished before powering down.
See [shell reference](shell.md) for syntax and script examples.

## Graphics and programming

TESSERA opens the simulation; observe the generation and population as
the pattern evolves. Native graphics, simulation controls, and exit were confirmed by the
owner on the physical qualification build. Follow on-screen controls and do not confuse a
photo of a running simulation with qualification of every input.

PAINT is a keyboard-controlled sketchpad: WASD moves, Space draws,
[ and ] select ink, C clears, Q/Esc exits. It does not save drawings
yet. REVERSI is a two-player prototype. BURROWS/STARTX is a graphical
launcher, not a complete window manager. Tab/WASD selects, Enter or
1–6 launches, and Esc at the launcher returns to the command line. Closing
a graphical app returns to Burrows; for Files, Resources and Calendar, press
Esc after reading the output. Direct shell launches return to the shell.
The owner confirmed these return paths during physical qualification.

PILOT provides a simple text programming environment in the latest
development source. Try:

    T:HELLO FROM VEGA
    E:
    /RUN

/LIST shows source, /NEW clears it, /QUIT or Esc exits. Instructions,
variable and label letters, and console commands accept either case.
Text, match strings, user answers, and saved source retain their original
case. Runtime errors identify the source line and reason. Programs are
bounded to 24 lines. With a mounted SD card, /SAVE NAME.PIL creates a new
file (never overwrites) and /LOAD NAME.PIL loads it; a failed load retains
the current program.
See [universal applications](UNIVERSAL_APPS.md). The [application guide](applications.md)
distinguishes initial implementations from the roadmap.

## Networking and remote console (optional)

Use WIFI STATUS to inspect connectivity. Network use is opt-in; follow
[network setup](network.md) and [authenticated remote console](remote.md)
with a trusted local network. USB pairing is documented; credentials
must stay private. Avoid exposing a hardware-control service to the
Internet. The remote console is not a copy of the local VGA screen,
and not every local interactive app operates remotely.

## Troubleshooting

- No video: verify board revision and VGA monitor; don't change GPIO
  assignments without matching hardware evidence.
- Keyboard missing: connect with power off and check PS/2 identity.
- SD missing: check FAT32/spare card; mount does not format on failure.
- Note buffer unavailable: run MEM/PSRAM for resource diagnostics.
- Command unknown: check VER and HELP; commands may be absent
  on older firmware.
- Unexpected reset: capture build and boot log, save the card, restore
  the known-good image only through the documented recovery path.

[Technical guide](TECHNICAL_GUIDE.md) | [Lab notes](lab-notes.md) |
[Roadmap](roadmap.md).

## 2.0 development desktop and examples

STARTX opens all six pages. P/N changes page; Esc exits. View APPS for the
complete command list. To try the preloaded samples, load DEMO.PIL from PILOT,
CONTACT.CSV from CONTACTS, or SHEET.CSV from SHEET. Save under a new filename.
The local Link center provides optional network and paired host access; see
[install images](INSTALL_IMAGES.md) and [2.0 roadmap](ROADMAP_2_0.md).

### Workshop and games (2.0 development)

- **Browser:** W/S, Enter or click opens a file in Editor; C copies to a new
  filename. Esc returns. The list covers /VEGA/DATA, not the entire filesystem.
- **Editor:** OPEN, LIST, APPEND, INSERT, REPLACE, DELETE, SAVEAS, NEW, QUIT.
  SAVEAS always creates a new 8.3 file name.
- **Records:** SET key value, GET, LIST, DELETE, LOAD, SAVEAS, QUIT.
- **BMP:** enter a 24-bit uncompressed BMP filename, max 320x240.
- **WAV:** enter an 8-bit mono PCM WAV at 8, 11.025, or 16 kHz. Esc stops,
  +/- adjusts volume. Hardware playback qualification is pending.
- **Snake:** WASD, P pause, R restart, Q quit.
- **Mines:** WASD, Space reveal, F flag, R restart, Q quit.

The demo card includes EDIT.TXT, SAMPLE.BMP and RECORDS.DAT. For a basic
computer-to-computer communication demo, run on an accessible trusted peer:
`python3 tools/vega_peer_demo.py --bind YOUR_PRIVATE_IPV4 --port 8765`.
On Vega select TCP terminal and enter that IPv4 address and 8765. Send
a line, verify the echo, then QUIT. This demo is plaintext, not for secrets.
Use the authenticated TLS transfer tools for files.

### HB BASIC and persistent graphics (2.0 development)

BASIC runs the genuine HB BASIC 6502 engine. Try PRINT 2+3, then
10 PRINT "HELLO VEGA", 20 END, RUN. SAVE creates DATA/BASIC.HBB and
LOAD restores it without overwriting an existing file. Esc exits at
the prompt or requests interrupt during execution. No physical GPIO access.

Paint file and Life file launch a named 8.3 DATA file. F saves a new
file; L loads an existing one. A save never overwrites an existing
file. Paint uses VGP1 (32x24 inks), Life uses VGT1 (64x64 cells, rule,
edge mode and generation). A malformed file is rejected.

HB Link Life worker: on the paired Mac, run
python3 tools/vega_hb_link.py --host VEGA_PRIVATE_IPV4 0004080e00
for an authenticated TLS Life stripe. The adapter validates the result
against a reference and can be imported as compute(host, rows) by an HB Link
coordinator. No room identity is impersonated; existing HB Link room
messaging has not been extended to Vega. No physical run yet.
