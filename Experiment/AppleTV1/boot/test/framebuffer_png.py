#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Convert a verified 720p synthetic framebuffer dump to a PNG."""
import argparse
from pathlib import Path
import struct
import zlib

def chunk(tag, data):
    return (struct.pack(">I", len(data)) + tag + data +
            struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff))

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("raw", type=Path)
    p.add_argument("png", type=Path)
    a = p.parse_args()
    w, h, stride = 1280, 720, (1280 + 32) * 4
    data = a.raw.read_bytes()
    if len(data) != stride * h:
        p.error("unexpected framebuffer size")
    rows = []
    for y in range(h):
        row = data[y * stride:y * stride + w * 4]
        rgb = bytearray(w * 3)
        rgb[0::3], rgb[1::3], rgb[2::3] = row[2::4], row[1::4], row[0::4]
        rows.append(b"\0" + rgb)
    a.png.write_bytes(b"\x89PNG\r\n\x1a\n" +
                      chunk(b"IHDR", struct.pack(">2I5B", w, h, 8, 2, 0, 0, 0)) +
                      chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) +
                      chunk(b"IEND", b""))

if __name__ == "__main__":
    main()
