#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise actual UHCI transactions with QEMU USB HID, not PS/2."""
import argparse
import json
from pathlib import Path
import socket
import subprocess
import tempfile
import time
from qemu_desktop import firmware, command, FB

def run(qemu, image, reference, gate, capture, *, bad_map=False, storage=False, hub_mode=False):
    length = 672 * 480 * 4
    with tempfile.TemporaryDirectory(prefix="vega-usb-") as directory:
        work = Path(directory)
        firmware(work, image.read_bytes(), 640, 480, owned=not bad_map)
        cmd = [qemu, "-machine", "pc,accel=tcg", "-cpu", "qemu32", "-m", "320",
               "-kernel", str(work / "smoke.elf"), "-display", "none", "-serial",
               "none", "-monitor", "none", "-nic", "none", "-no-reboot", "-no-shutdown",
               "-usb",
               "-qmp", f"unix:{work / 'qmp.sock'},server=on,wait=off"]
        sentinel = work / "storage.img"
        if hub_mode:
            cmd += ["-device", "usb-hub,id=hub,port=1,ports=8,port-power=on",
                    "-device", "usb-kbd,id=kbd,port=1.1",
                    "-device", "usb-mouse,id=mouse,port=1.8",
                    "-device", "usb-hub,id=nested,port=1.4,ports=4"]
        else:
            cmd += ["-device", "usb-kbd,id=kbd,port=1"]
        if storage or hub_mode:
            sentinel.write_bytes(b"VEGA READ ONLY" * 65536)
            before = sentinel.read_bytes()
            cmd += ["-drive", f"if=none,id=probe,file={sentinel},format=raw,readonly=on",
                    "-device", "usb-storage,id=storage,drive=probe,port=" + ("1.3" if hub_mode else "2")]
        elif not hub_mode:
            cmd += ["-device", "usb-mouse,id=mouse,port=2"]
        with (work / "qemu.log").open("wb") as log:
            proc = subprocess.Popen(cmd, stdout=log, stderr=log)
            try:
                with socket.socket(socket.AF_UNIX) as client:
                    deadline = time.monotonic() + 15
                    while True:
                        if proc.poll() is not None or time.monotonic() >= deadline:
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
                        raw = work / "fb.raw"

                        def verify(page, transport="usb"):
                            expected = work / "expected.raw"
                            subprocess.run([str(reference), "480", transport,
                                            page, str(expected)], check=True,
                                           stdout=subprocess.DEVNULL)
                            goal = expected.read_bytes()
                            deadline = time.monotonic() + 20
                            while time.monotonic() < deadline:
                                command(stream, "pmemsave", {"val": FB, "size": length,
                                                            "filename": str(raw)})
                                frame = raw.read_bytes()
                                if frame == goal:
                                    print(f"PASS: {transport} {page} exact pixels", flush=True)
                                    return
                                time.sleep(0.15)
                            for candidate in ("usb", "usb-keyboard", "usb-mouse", "usb-none",
                                              "usb-empty", "usb-gate", "usb-hub", "usb-hub-keyboard",
                                              "usb-hub-mouse", "usb-hub-empty", "physical"):
                                subprocess.run([str(reference), "480", candidate,
                                                page, str(expected)], check=True,
                                               stdout=subprocess.DEVNULL)
                                if frame == expected.read_bytes():
                                    print(f"Observed framebuffer: {candidate} {page}", flush=True)
                            if capture:
                                capture.write_bytes(frame)
                            raise RuntimeError(f"expected {transport} {page}")

                        def key(name):
                            command(stream, "send-key", {"keys": [{"type": "qcode", "data": name}],
                                                         "hold-time": 100})
                            time.sleep(0.25)

                        def move(axis, value):
                            command(stream, "input-send-event",
                                    {"events": [{"type": "rel", "data": {"axis": axis, "value": value}}]})
                            time.sleep(0.25)

                        def click(button):
                            for down in (True, False):
                                command(stream, "input-send-event",
                                        {"events": [{"type": "btn",
                                                     "data": {"button": button, "down": down}}]})
                                time.sleep(0.15)

                        if bad_map:
                            verify("desktop", "usb-gate")
                            return
                        if gate:
                            verify("desktop", "usb-none")
                            return
                        if hub_mode:
                            verify("desktop", "usb-hub")
                            key("ret"); verify("tessera", "usb-hub")
                            key("spc"); verify("step", "usb-hub")
                            key("r"); verify("tessera", "usb-hub")
                            key("esc"); verify("desktop", "usb-hub")
                            move("x", 32); verify("selected1", "usb-hub")
                            move("y", 32); verify("selected3", "usb-hub")
                            click("left"); verify("resources", "usb-hub")
                            click("right"); verify("selected3", "usb-hub")
                            command(stream, "device_del", {"id": "kbd"})
                            verify("selected3", "usb-hub-mouse")
                            command(stream, "device_add", {"driver": "usb-kbd", "id": "kbd2", "port": "1.2"})
                            verify("selected3", "usb-hub")
                            command(stream, "device_del", {"id": "mouse"})
                            verify("selected3", "usb-hub-keyboard") # port 8 bitmap second byte
                            command(stream, "device_add", {"driver": "usb-mouse", "id": "mouse2", "port": "1.8"})
                            verify("selected3", "usb-hub")
                            key("ret"); verify("resources", "usb-hub")
                            key("esc"); verify("selected3", "usb-hub")
                            # Storage and nested hub never configured. Detach all children,
                            # then verify hub hotplug (including different root addresses).
                            for device in ("kbd2", "mouse2", "storage", "nested"):
                                command(stream, "device_del", {"id": device})
                                time.sleep(0.15)
                            verify("selected3", "usb-hub-empty")
                            command(stream, "device_del", {"id": "hub"})
                            verify("selected3", "usb-empty")
                            command(stream, "device_add", {"driver": "usb-hub", "id": "hub2",
                                    "port": "2", "ports": 4, "port-power": False})
                            verify("selected3", "usb-hub-empty")
                            command(stream, "device_add", {"driver": "usb-kbd", "id": "kbd3", "port": "2.1"})
                            verify("selected3", "usb-hub-keyboard")
                            command(stream, "device_add", {"driver": "usb-mouse", "id": "mouse3", "port": "2.4"})
                            verify("selected3", "usb-hub")
                            key("ret"); verify("resources", "usb-hub")
                            assert sentinel.read_bytes() == before
                            print("PASS: 8-port and 4-port hubs, topology/address changes, nested hub and storage rejected", flush=True)
                            if capture: capture.write_bytes(raw.read_bytes())
                            return
                        if storage:
                            verify("desktop", "usb-keyboard")
                            key("ret"); verify("tessera", "usb-keyboard")
                            assert sentinel.read_bytes() == before
                            print("PASS: read-only synthetic mass storage ignored", flush=True)
                            return
                        verify("desktop")
                        key("ret"); verify("tessera")
                        key("spc"); verify("step")
                        key("r"); verify("tessera")
                        key("esc"); verify("desktop")
                        move("x", 32); verify("selected1")
                        move("y", 32); verify("selected3")
                        click("left"); verify("resources")
                        click("right"); verify("selected3")
                        command(stream, "device_del", {"id": "kbd"})
                        verify("selected3", "usb-mouse")
                        command(stream, "device_add", {"driver": "usb-kbd", "id": "kbd2", "port": "1"})
                        verify("selected3")
                        key("ret"); verify("resources")
                        if capture:
                            capture.write_bytes(raw.read_bytes())
            finally:
                if proc.poll() is None:
                    proc.terminate()
                try:
                    proc.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("physical_input", type=Path)
    parser.add_argument("usb_emulator", type=Path)
    parser.add_argument("reference", type=Path)
    parser.add_argument("--qemu", default="qemu-system-i386")
    parser.add_argument("--capture", type=Path)
    args = parser.parse_args()
    run(args.qemu, args.physical_input.resolve(), args.reference.resolve(), True, args.capture)
    run(args.qemu, args.usb_emulator.resolve(), args.reference.resolve(), False, args.capture,
        bad_map=True)
    run(args.qemu, args.usb_emulator.resolve(), args.reference.resolve(), False, args.capture,
        storage=True)
    run(args.qemu, args.usb_emulator.resolve(), args.reference.resolve(), False, args.capture)
    run(args.qemu, args.usb_emulator.resolve(), args.reference.resolve(), False, args.capture, hub_mode=True)

if __name__ == "__main__":
    main()
