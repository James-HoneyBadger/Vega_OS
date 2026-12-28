#!/bin/sh
set -eu
cd "$(dirname "$0")/source"
python3 m6502_to_ca65.py --platform badge --source upstream/m6502.asm --output build/basic-badge-generated.s
rm -f build/basic.s
patch -o build/basic.s build/basic-badge-generated.s < picoware-engine.patch
(cd build && ca65 --cpu 6502 basic.s -o basic.o && ca65 --cpu 6502 adapter.s -o adapter.o && ld65 -C picoware.cfg basic.o adapter.o -o ../../basic-ram.bin)
