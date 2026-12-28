# HB BASIC for Vega 2.0
The exact 32 KiB assembled RAM image is from the owner-qualified PicoWare HB BASIC
candidate (Gizmo_OS 565cb26301dde91df3097d47bbe061fd7a4cb3eb, Microsoft
6502 BASIC V1.1; MIT). Included upstream source, conversion, HBU adapter and
patch reconstruct it with cc65; the original Microsoft notice is retained.
Vega uses a new bounded GPL-3.0-only C++ 6502 runtime rather than py65 or a
substitute BASIC parser. Run rebuild.sh with ca65/ld65, Python and patch.
The memory image contains only the licensed interpreter and virtual adapter,
not proprietary firmware. Hardware is not exposed to BASIC PEEK/POKE/USR.
Vega stores one create-only tokenized BASIC.HBB file in DATA (raw token bytes;
not the PicoWare text envelope); use file manager to copy/rename the old file
before another SAVE. LOAD validates before changing current program. Esc
at input exits; during execution requests interrupt. Physical acceptance
and comprehensive CPU conformance are still pending.
