#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build regular-file install images. Never opens a target block device."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SECTOR = 512
START = 2048
TOTAL = 128 * 1024 * 1024 // SECTOR
FLASH_SIZE = 4 * 1024 * 1024
FLASH_FILES = {'0x1000': 'bootloader/bootloader.bin', '0x8000': 'partition_table/partition-table.bin', '0x10000': 'vega_os.bin'}


def call(*args):
    subprocess.run(args, check=True)


def flash_image(build, output):
    manifest = json.loads((build / 'flasher_args.json').read_text())
    if manifest['flash_files'] != FLASH_FILES:
        raise ValueError('Unexpected flash layout')
    if manifest['flash_settings'] != {'flash_mode': 'dio', 'flash_size': '4MB', 'flash_freq': '40m'}:
        raise ValueError('Unexpected flash settings')
    image = bytearray(b'\xff' * FLASH_SIZE)
    limits = [0x8000, 0x9000, 0x310000]
    for (address, name), limit in zip(FLASH_FILES.items(), limits):
        offset = int(address, 16)
        data = (build / name).read_bytes()
        if not data or offset + len(data) > limit:
            raise ValueError(f'Invalid image size: {name}')
        if offset in (0x1000, 0x10000) and (len(data) < 4 or data[0] != 0xe9 or data[2:4] != b'\x02\x20'):
            raise ValueError(f'ESP32 DIO/4MB/40MHz header mismatch: {name}')
        image[offset:offset + len(data)] = data
    with output.open('xb') as f:
        f.write(image)


def sd_image(output):
    # Format a disposable *file*, populate it using mtools without mounting,
    # and independently verify payload round-trip and FAT32 filesystem.
    with tempfile.TemporaryDirectory(prefix='vega-sd-') as temp:
        part = Path(temp) / 'partition.img'
        with part.open('xb') as f:
            f.truncate((TOTAL - START) * SECTOR)
        call('mkfs.fat', '-F', '32', '-s', '1', '-h', str(START), '-n', 'VEGA_SD', str(part))
        for item in sorted((ROOT / 'sdcard').iterdir()):
            call('mcopy', '-i', str(part), '-s', str(item), '::/')
        call('fsck.fat', '-n', str(part))
        checked = Path(temp) / 'checked'
        checked.mkdir()
        call('mcopy', '-i', str(part), '-s', '::/*', str(checked))
        def hashes(root):
            return {str(p.relative_to(root)).upper(): hashlib.sha256(p.read_bytes()).digest() for p in root.rglob('*') if p.is_file()}
        if hashes(ROOT / 'sdcard') != hashes(checked):
            raise ValueError('SD payload round-trip mismatch')
        mbr = bytearray(SECTOR)
        # One FAT32 LBA primary partition at the conventional 1 MiB offset.
        entry = struct.pack('<B3sB3sII', 0, b'\xfe\xff\xff', 0x0c, b'\xfe\xff\xff', START, TOTAL - START)
        mbr[446:462] = entry
        mbr[510:512] = b'\x55\xaa'
        with output.open('xb') as f:
            f.write(mbr)
            f.seek(START * SECTOR)
            with part.open('rb') as source:
                shutil.copyfileobj(source, f)
        if output.stat().st_size != TOTAL * SECTOR:
            raise ValueError('SD image length mismatch')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True, help='ESP-IDF build output directory')
    parser.add_argument('--out', type=Path, required=True, help='New output directory (must not exist)')
    args = parser.parse_args()
    args.out.mkdir(parents=False, exist_ok=False)
    flash_image(args.build, args.out / 'vega-factory-4m.bin')
    sd_image(args.out / 'vega-system-card.img')
    shutil.copyfile(args.build / 'vega_os.bin', args.out / 'vega_os.bin')
    shutil.copyfile(ROOT / 'docs/INSTALL_IMAGES.md', args.out / 'INSTALL.md')
    for name in ('LICENSE',):
        shutil.copyfile(ROOT / name, args.out / name)
    # Host tools for paired remote console and file transfers accompany the kit.
    shutil.copytree(ROOT / 'tools', args.out / 'tools', ignore=shutil.ignore_patterns('__pycache__', '*.pyc', 'verify_install_images.py'))
    shutil.copytree(ROOT / 'docs', args.out / 'docs')
    shutil.copytree(ROOT / 'sdcard', args.out / 'sdcard')
    shutil.copytree(ROOT / 'apps/pilot', args.out / 'notices/pilot')
    shutil.copyfile(ROOT / 'apps/hb_basic/Microsoft-MIT.txt', args.out / 'notices/HB-BASIC-Microsoft-MIT.txt')
    shutil.copyfile(ROOT / 'apps/tesseragrid/LICENSE', args.out / 'notices/TesseraGrid-LICENSE')
    fabgl = args.build.parent / 'managed_components/fdivitto__fabgl'
    if fabgl.is_dir():
        notices = [p for p in fabgl.iterdir() if p.is_file() and p.name.lower().startswith(('license', 'copying', 'notice'))]
        if not notices:
            raise ValueError('FabGL license not found')
        for notice in notices:
            shutil.copyfile(notice, args.out / 'notices' / ('FabGL-' + notice.name))
        shutil.copytree(fabgl, args.out / 'source-deps/fdivitto__fabgl', ignore=shutil.ignore_patterns('.*', '__pycache__', '*.pyc'))
    else:
        raise ValueError('Pinned FabGL component not found')
    call('git', '-C', str(ROOT), 'archive', '--format=zip', '-o', str(args.out.resolve() / 'vega-source.zip'), 'HEAD')
    commit = subprocess.check_output(['git', '-C', str(ROOT), 'rev-parse', 'HEAD'], text=True).strip()
    (args.out / 'BUILD.txt').write_text(f'Firmware source: {commit}\nESP-IDF 6.1 and pinned FabGL2 2.0.0 (patched component source included).\nSee docs/INSTALL_IMAGES.md.\n')
    sums = []
    for p in sorted(args.out.rglob('*')):
        if p.is_file():
            with p.open('rb') as f:
                digest = hashlib.file_digest(f, 'sha256').hexdigest()
            sums.append(f'{digest}  {p.relative_to(args.out)}\n')
    (args.out / 'SHA256SUMS.txt').write_text(''.join(sums))

if __name__ == '__main__':
    main()
