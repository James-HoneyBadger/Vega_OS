#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Synthetic IA-32 boot. Compare actual guest pixels to host-rendered frames."""

import argparse
import json
from pathlib import Path
import socket
import struct
import subprocess
import tempfile
import time

HERE = Path(__file__).resolve().parent
FB = 0x10000000


def firmware(work, macho, width, height, owned=True):
    if (not 4096 <= len(macho) < 1024 * 1024 or len(macho) % 4096 or
            macho[:4] != b"\xce\xfa\xed\xfe"):
        raise ValueError("expected small page-aligned static Mach-O")
    end = 0x100000 + len(macho)
    ranges = [(0, 0, 0x100000), (2 if owned else 7, 0x100000, end), (7, end, 0x0C000000),
              (0, 0x0C000000, 0x10000000)]
    efi_map = b"".join(struct.pack("<IIQQQQQ", typ, 0, lo, 0,
                                  (hi - lo) // 4096, 0, 0)
                       for typ, lo, hi in ranges)
    args = bytearray(1128)
    struct.pack_into("<HH", args, 0, 4, 1)
    struct.pack_into("<4I", args, 1028, 0x0F002000, len(efi_map), 48, 1)
    struct.pack_into("<6I", args, 1044, FB, 2, (width + 32) * 4,
                     width, height, 32)
    struct.pack_into("<2I", args, 1076, 0x100000, len(macho))
    args[1096] = 32
    for name, data in (("args.bin", args), ("map.bin", efi_map), ("macho.bin", macho)):
        (work / name).write_bytes(data)
    subprocess.run(["gcc", "-m32", "-c", str(HERE / "smoke.S"), "-o", "smoke.o"],
                   cwd=work, check=True)
    subprocess.run(["ld", "-m", "elf_i386", "--build-id=none", "-T",
                    str(HERE / "smoke.ld"), "-o", "smoke.elf", "smoke.o"],
                   cwd=work, check=True)


def command(stream, name, args=None):
    request = {"execute": name}
    if args:
        request["arguments"] = args
    stream.write((json.dumps(request) + "\n").encode())
    while True:
        line = stream.readline()
        if not line:
            raise RuntimeError("QMP disconnected")
        reply = json.loads(line)
        if "error" in reply:
            raise RuntimeError(reply["error"])
        if "return" in reply:
            return reply["return"]


def compare(stream, work, reference, mode, emulator, page, length):
    expected = work / "expected.raw"
    actual = work / "actual.raw"
    subprocess.run([str(reference), mode, "qemu" if emulator else "physical",
                    page, str(expected)], check=True, stdout=subprocess.DEVNULL)
    expected_bytes = expected.read_bytes()
    assert len(expected_bytes) == length
    end = time.monotonic() + 12
    while time.monotonic() < end:
        command(stream, "pmemsave", {"val": FB, "size": length, "filename": str(actual)})
        if actual.read_bytes() == expected_bytes:
            print(f"PASS: {mode} {('interactive' if emulator else 'safe-halt')} {page} - exact framebuffer and pitch padding", flush=True)
            return
        time.sleep(0.15)
    raise RuntimeError(f"framebuffer mismatch: {mode} {page}")


def run(qemu, image, reference, mode, emulator, capture=None):
    w, h = (1280, 720) if mode == "720" else (640, 480)
    with tempfile.TemporaryDirectory(prefix="vega-atv-") as directory:
        work = Path(directory)
        firmware(work, image.read_bytes(), w, h)
        with (work / "qemu.log").open("wb") as log:
            proc = subprocess.Popen(
                [qemu, "-machine", "pc,accel=tcg", "-cpu", "qemu32",
                 "-m", "320", "-kernel", str(work / "smoke.elf"),
                 "-display", "none", "-serial", "none", "-monitor", "none",
                 "-nic", "none", "-no-reboot", "-no-shutdown",
                 "-qmp", f"unix:{work / 'qmp.sock'},server=on,wait=off"],
                stdout=log, stderr=log)
            try:
                with socket.socket(socket.AF_UNIX) as client:
                    deadline = time.monotonic() + 15
                    while True:
                        if proc.poll() is not None or time.monotonic() > deadline:
                            raise RuntimeError("QMP startup failed")
                        try:
                            client.connect(str(work / "qmp.sock"))
                            break
                        except (FileNotFoundError, ConnectionRefusedError):
                            time.sleep(0.1)
                    client.settimeout(5)
                    with client.makefile("rwb", buffering=0) as stream:
                        assert "QMP" in json.loads(stream.readline())
                        command(stream, "qmp_capabilities")
                        length = (w + 32) * h * 4

                        def verify(page):
                            compare(stream, work, reference, mode, emulator, page, length)

                        def key(name):
                            reply = command(stream, "human-monitor-command",
                                            {"command-line": f"sendkey {name} 100"})
                            if reply:
                                raise RuntimeError(reply)
                            time.sleep(0.2)

                        verify("desktop")
                        if capture:
                            # Save exactly the verified guest framebuffer for documentation.
                            capture.write_bytes((work / "actual.raw").read_bytes())
                        if emulator:
                            key("ret")
                            verify("tessera")
                            key("spc")
                            verify("step")
                            key("r")
                            verify("tessera")
                            key("esc")
                            verify("desktop")
                            key("right")
                            key("down")
                            verify("selected3")
                            key("ret")
                            verify("resources")
                            key("esc")
                            verify("selected3")
            finally:
                if proc.poll() is None:
                    proc.terminate()
                try:
                    proc.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("physical", type=Path)
    p.add_argument("emulator", type=Path)
    p.add_argument("reference", type=Path)
    p.add_argument("--qemu", default="qemu-system-i386")
    p.add_argument("--capture-720", type=Path)
    a = p.parse_args()
    run(a.qemu, a.physical.resolve(), a.reference.resolve(), "480", False)
    run(a.qemu, a.physical.resolve(), a.reference.resolve(), "720", False, a.capture_720)
    run(a.qemu, a.emulator.resolve(), a.reference.resolve(), "480", True)


if __name__ == "__main__":
    main()
