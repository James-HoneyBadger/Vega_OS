#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
import importlib.util
from pathlib import Path
import subprocess
import sys
import struct
import tempfile
import unittest
import zipfile

spec = importlib.util.spec_from_file_location('verify_images', Path(__file__).resolve().parents[1] / 'tools/verify_install_images.py')
v = importlib.util.module_from_spec(spec)
spec.loader.exec_module(v)
COMMIT = 'a' * 40


class InstallVerifierTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        p = self.root
        for name in ('INSTALL.md', 'LICENSE', 'sdcard/VEGA/DATA/DEMO.PIL'):
            path = p / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('test')
        (p / 'BUILD.txt').write_text('Firmware source: ' + COMMIT + '\n')
        with zipfile.ZipFile(p / 'vega-source.zip', 'w') as z:
            z.writestr('README.md', 'test')
            z.comment = COMMIT.encode()
        app = b'\xe9\x03\x02\x20demo'
        (p / 'vega_os.bin').write_bytes(app)
        flash = bytearray(b'\xff' * v.FLASH_SIZE)
        flash[0x1000:0x1004] = app[:4]
        flash[v.APP_OFFSET:v.APP_OFFSET+len(app)] = app
        for i, entry in enumerate([(1, 2, 0x9000, 0x6000, b'nvs'), (1, 1, 0xf000, 0x1000, b'phy_init'), (0, 0, v.APP_OFFSET, v.APP_LIMIT-v.APP_OFFSET, b'factory')]):
            struct.pack_into('<HBBII16sI', flash, 0x8000+i*32, 0x50aa, *entry, 0)
        (p / 'vega-factory-4m.bin').write_bytes(flash)
        count = v.SD_SIZE//v.SECTOR-v.START
        mbr = bytearray(v.SECTOR)
        struct.pack_into('<B3sB3sII', mbr, 446, 0, b'\xfe\xff\xff', 0x0c, b'\xfe\xff\xff', v.START, count)
        mbr[510:512] = b'\x55\xaa'
        boot = bytearray(v.SECTOR)
        struct.pack_into('<H', boot, 11, v.SECTOR)
        struct.pack_into('<II', boot, 28, v.START, count)
        boot[82:90] = b'FAT32   '
        boot[510:512] = b'\x55\xaa'
        with (p / 'vega-system-card.img').open('wb') as f:
            f.write(mbr)
            f.seek(v.START*v.SECTOR)
            f.write(boot)
            f.truncate(v.SD_SIZE)
        self.update_manifest()

    def pin(self):
        return v.digest(self.root / v.MANIFEST)

    def test_repacked_kit(self):
        original = self.pin()
        (self.root / 'INSTALL.md').write_text('replacement')
        self.update_manifest()
        with self.assertRaisesRegex(ValueError, 'trusted release digest'):
            v.verify(self.root, COMMIT, original)

    def test_cli(self):
        marker = self.root / 'executed'
        for name in ('verify_install_images.py', 'hashlib.py'):
            (self.root / name).write_text("open('executed', 'w').close()")
        self.update_manifest()
        cmd = [sys.executable, '-I', v.__file__, str(self.root)]
        commit = ['--expect-commit', COMMIT]
        pin = ['--manifest-sha256', self.pin()]
        for flags, code in [(commit, 2), (pin, 2), (commit + pin, 0),
                            (commit + ['--manifest-sha256', 'bad'], 1),
                            (commit + ['--manifest-sha256', '0'*64], 1)]:
            result = subprocess.run(cmd + flags, cwd=self.root, capture_output=True)
            self.assertEqual(result.returncode, code, result.stderr)
            self.assertFalse(marker.exists())

    def update_manifest(self):
        (self.root / v.MANIFEST).write_text(''.join(v.digest(f)+'  '+f.relative_to(self.root).as_posix()+'\n'
            for f in sorted(self.root.rglob('*')) if f.is_file() and f.name != v.MANIFEST))

    def test_valid(self):
        self.assertEqual(v.verify(self.root, COMMIT, self.pin()), (8, 8, COMMIT))
        with self.assertRaisesRegex(ValueError, 'requested commit'):
            v.verify(self.root, 'b'*40, self.pin())

    def test_corrupt(self):
        (self.root/'vega_os.bin').write_bytes(b'bad')
        with self.assertRaisesRegex(ValueError, 'Checksum mismatch'):
            v.verify(self.root, COMMIT, self.pin())
        self.update_manifest()
        with self.assertRaisesRegex(ValueError, 'partition bounds'):
            v.verify(self.root, COMMIT, self.pin())

    def test_missing_or_extra(self):
        (self.root/'unlisted').write_text('x')
        with self.assertRaisesRegex(ValueError, 'extra=unlisted'):
            v.verify(self.root, COMMIT, self.pin())

    def test_rehashed_wrong_card(self):
        with (self.root/'vega-system-card.img').open('r+b') as f:
            f.seek(510); f.write(b'xx')
        self.update_manifest()
        with self.assertRaisesRegex(ValueError, 'MBR signature'):
            v.verify(self.root, COMMIT, self.pin())

    def test_unsafe_manifest(self):
        with (self.root/v.MANIFEST).open('a') as f:
            f.write('0'*64+'  ../escape\n')
        with self.assertRaisesRegex(ValueError, 'Unsafe'):
            v.verify(self.root, COMMIT, self.pin())


if __name__ == '__main__':
    unittest.main()
