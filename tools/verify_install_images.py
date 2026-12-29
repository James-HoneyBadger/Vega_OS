#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Read-only Vega 2.0 install-kit verification; never opens a device or writes media."""
import argparse
import hashlib
from pathlib import Path, PurePosixPath
import re
import struct
import sys
import zipfile

FLASH_SIZE = 4 * 1024 * 1024
SD_SIZE = 128 * 1024 * 1024
SECTOR = 512
START = 2048
APP_OFFSET = 0x10000
APP_LIMIT = 0x310000
MANIFEST = 'SHA256SUMS.txt'
REQUIRED = {'BUILD.txt', 'INSTALL.md', 'LICENSE', 'vega_os.bin',
            'vega-factory-4m.bin', 'vega-system-card.img', 'vega-source.zip',
            'sdcard/VEGA/DATA/DEMO.PIL'}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def verify_manifest(root, expected_digest):
    require(root.is_dir() and not root.is_symlink(), 'Unpack the kit into a normal directory')
    manifest = root / MANIFEST
    require(manifest.is_file() and not manifest.is_symlink(), 'Missing checksum manifest')
    raw = manifest.read_bytes()
    require(re.fullmatch('[0-9a-f]{64}', expected_digest) is not None
            and hashlib.sha256(raw).hexdigest() == expected_digest,
            'Manifest does not match trusted release digest')
    expected = {}
    for line in raw.decode('utf-8').splitlines():
        match = re.fullmatch(r'([0-9a-f]{64})  (.+)', line)
        require(match is not None, 'Malformed checksum entry')
        checksum, name = match.groups()
        rel = PurePosixPath(name)
        require(not rel.is_absolute() and '\\' not in name and name == rel.as_posix()
                and '..' not in rel.parts and name not in ('.', MANIFEST)
                and name not in expected, 'Unsafe or duplicate checksum path: ' + name)
        expected[name] = checksum
    actual = set()
    for path in root.rglob('*'):
        require(not path.is_symlink(), 'Symbolic link in kit: ' + str(path.relative_to(root)))
        if path.is_file() and path != manifest:
            actual.add(path.relative_to(root).as_posix())
        else:
            require(path.is_dir() or path == manifest, 'Not a regular kit file')
    require(REQUIRED <= actual, 'Missing required files: ' + ', '.join(sorted(REQUIRED - actual)))
    require(actual == set(expected), 'Manifest/file mismatch: missing=' + ', '.join(sorted(set(expected) - actual))
            + '; extra=' + ', '.join(sorted(actual - set(expected))))
    for name, checksum in expected.items():
        require(digest(root / name) == checksum, 'Checksum mismatch: ' + name)
    return len(expected)


def verify_flash(root):
    factory_path = root / 'vega-factory-4m.bin'
    app_path = root / 'vega_os.bin'
    require(factory_path.stat().st_size == FLASH_SIZE, 'Factory image is not exactly 4 MiB')
    require(4 <= app_path.stat().st_size <= APP_LIMIT - APP_OFFSET, 'Application outside factory partition bounds')
    factory = factory_path.read_bytes()
    app = app_path.read_bytes()
    header_ok = lambda b: len(b) >= 4 and b[0] == 0xe9 and b[2:4] == b'\x02\x20'
    require(header_ok(factory[0x1000:0x1004]) and header_ok(app), 'Unexpected ESP32 DIO/4MB/40MHz header')
    require(factory[APP_OFFSET:APP_OFFSET + len(app)] == app, 'Factory and application-only firmware differ')
    expected = [(1, 2, 0x9000, 0x6000, b'nvs'), (1, 1, 0xf000, 0x1000, b'phy_init'),
                (0, 0, APP_OFFSET, APP_LIMIT - APP_OFFSET, b'factory')]
    for i, item in enumerate(expected):
        magic, kind, subtype, start, size, label, flags = struct.unpack_from('<HBBII16sI', factory, 0x8000 + i * 32)
        require(magic == 0x50aa and (kind, subtype, start, size, label.rstrip(b'\0')) == item and flags == 0,
                'Unexpected factory partition entry ' + str(i))
    require(factory[0x9000:APP_OFFSET] == b'\xff' * (APP_OFFSET - 0x9000), 'Factory configuration area is not erased')
    require(factory[APP_OFFSET + len(app):] == b'\xff' * (FLASH_SIZE - APP_OFFSET - len(app)), 'Unexpected bytes after application')
    return len(app)


def verify_card(root):
    card = root / 'vega-system-card.img'
    require(card.stat().st_size == SD_SIZE, 'System-card image is not exactly 128 MiB')
    sectors = SD_SIZE // SECTOR
    with card.open('rb') as f:
        mbr = f.read(SECTOR)
        require(mbr[510:512] == b'\x55\xaa', 'Missing MBR signature')
        active, _, kind, _, start, count = struct.unpack_from('<B3sB3sII', mbr, 446)
        require((active, kind, start, count) == (0, 0x0c, START, sectors - START), 'Unexpected FAT32 partition range')
        require(mbr[462:510] == b'\0' * 48, 'Unexpected extra partition')
        f.seek(start * SECTOR)
        boot = f.read(SECTOR)
    require(boot[510:512] == b'\x55\xaa' and struct.unpack_from('<H', boot, 11)[0] == SECTOR,
            'Invalid FAT boot-sector signature or sector size')
    require(struct.unpack_from('<I', boot, 28)[0] == START and struct.unpack_from('<I', boot, 32)[0] == count,
            'FAT32 volume does not match partition')
    require(boot[82:90] == b'FAT32   ', 'Unexpected filesystem type')


def verify(root, expected_commit, expected_digest):
    count = verify_manifest(root, expected_digest)
    app_bytes = verify_flash(root)
    verify_card(root)
    match = re.search(r'^Firmware source: ([0-9a-f]{40})$', (root / 'BUILD.txt').read_text(), re.MULTILINE)
    require(match is not None, 'Missing firmware source commit')
    commit = match.group(1)
    require(commit == expected_commit, 'Kit source commit does not match requested commit')
    with zipfile.ZipFile(root / 'vega-source.zip') as z:
        require(z.comment == commit.encode('ascii'), 'Source archive commit does not match BUILD.txt')
        require(z.testzip() is None, 'Source archive is damaged')
    return count, app_bytes, commit


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('kit', type=Path, help='Extracted kit directory')
    parser.add_argument('--expect-commit', required=True, help='Trusted full release commit')
    parser.add_argument('--manifest-sha256', required=True,
                        help='SHA256SUMS.txt digest from authenticated release metadata outside the kit')
    args = parser.parse_args()
    try:
        require(args.kit.resolve() not in Path(__file__).resolve().parents,
                'Use a trusted verifier outside the kit')
        files, size, commit = verify(args.kit, args.expect_commit, args.manifest_sha256)
    except (ValueError, OSError, zipfile.BadZipFile) as exc:
        print('FAIL: ' + str(exc), file=sys.stderr)
        return 1
    print(f'PASS against supplied pins: {files} files, {size} firmware bytes, 4 MiB flash and 128 MiB FAT32 image geometry; source {commit}')
    print('Read-only checks only. No flash, mount, hardware or FAT file-content test performed.')
    return 0


if __name__ == '__main__':
    sys.exit(main())
