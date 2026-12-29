# Vega/OS 2.0 development installation images

The ESP32 boots from its onboard SPI flash. The USB connector is used for
power, serial flashing and authorized pairing, not USB-stick boot. All
native applications are compiled into `vega_os.bin`; Burrows is opened
with `STARTX` or `BURROWS`. No individual applications need installing.

## Required preflight for either installation

Start with this guide and tools/verify_install_images.py from a separately
trusted, reviewed checkout. Never follow instructions or run code from
the download, including its source ZIP, before verification.

While online, obtain the full source commit and SHA-256 of SHA256SUMS.txt
for the intended build from an authenticated, maintainer-approved release
record. For a signed record verify its signature with the maintainer key
you already trust. Save both values and the trusted verifier separately
for offline use. Stop if that record is missing or cannot be authenticated.
A development workflow summary provides candidate values for review only.
Never derive the expected values from the download or its sidecars.

Offline, extract as an unprivileged user into a fresh private directory
with a safe extractor that rejects links and paths escaping the directory.
From outside it, set COMMIT and DIGEST to the saved lowercase hex values
(40 and 64 characters respectively) and run the trusted copy in isolation.

```sh
python3 -I /trusted/Vega_OS/tools/verify_install_images.py /private/kit \
  --expect-commit "$COMMIT" --manifest-sha256 "$DIGEST"
```

The script checks the supplied pins, not the release signature. It checks
the manifest bytes before parsing, then file hashes, firmware parity,
partition geometry and source identity. Stop on any error. Keep the tree
private and unchanged until use. These read-only checks do not qualify
hardware or repeat build-time FAT file round trips.

## Existing Vega (preferred upgrade)

Back up the flash and microSD. Confirm the exact VGA32 board, serial port,
4 MiB flash and matching partition table first. Use the application-only
image at 0x10000 on the verified compatible layout; do not replace bootloader,
NVS or SD data. Follow `docs/hardware.md` and the release-specific checks.

## Fresh or recovery installation (development, not yet qualified)

`vega-factory-4m.bin` is a full 4 MiB SPI-flash image with the CI bootloader,
partition table and all built-in apps. Unused regions are blank (0xFF),
including configuration. Only use at address 0 on a backed-up, explicitly
selected compatible board intended for fresh provisioning; it will replace
existing flash and reset settings. Do not use for an ordinary update.

`vega-system-card.img` is a 128 MiB MBR/FAT32 microSD image. Write it to a
spare card through a USB card reader with an image writer after confirming
the target. This replaces the card's partition table and existing data.
The card is data and examples, not boot firmware. The remainder of a larger
card is unallocated; alternatively FAT32-format a card of the desired size
and use `tools/prepare_sd.py` from the source checkout to copy the template
without replacing conflicting files. No network credentials are included.

1. Complete the offline preflight above. Stop on any failure.
2. Prepare the flash and SD media for the appropriate installation type.
3. With power off, connect VGA and PS/2 input, insert SD and power on.
4. Type `STARTX` for the six pages of built-in utilities and applications.
5. Press Esc for the shell. Network setup and remote access are explicit,
   optional actions in Link center; there is no default listener or key.

The package carries host-side tools for authenticated remote console and
file transfers. See `docs/remote.md`. `TCPTERM` is a separate local-LAN
plaintext line terminal, not a password-safe remote shell.

This is a development image until CI, actual device and fresh-install
qualification pass. Do not flash Vega I or replace 1.1 without approval.
