#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('images', Path(__file__).resolve().parents[1] / 'tools/build_install_images.py')
images = importlib.util.module_from_spec(spec)
spec.loader.exec_module(images)

class TestFlash(unittest.TestCase):
    def test_layout_and_no_overwrite(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / 'bootloader').mkdir()
            (root / 'partition_table').mkdir()
            values = {'bootloader/bootloader.bin': b'\xe9\x03\x02\x20boot', 'partition_table/partition-table.bin': b'part', 'vega_os.bin': b'\xe9\x06\x02\x20app'}
            for name, value in values.items():
                (root / name).write_bytes(value)
            manifest = {'flash_files': images.FLASH_FILES, 'flash_settings': {'flash_mode': 'dio', 'flash_size': '4MB', 'flash_freq': '40m'}}
            (root / 'flasher_args.json').write_text(json.dumps(manifest))
            out = root / 'out.bin'
            images.flash_image(root, out)
            data = out.read_bytes()
            self.assertEqual(len(data), images.FLASH_SIZE)
            for address, name in images.FLASH_FILES.items():
                offset = int(address, 16)
                self.assertEqual(data[offset:offset + len(values[name])], values[name])
            self.assertEqual(data[0x9000:0xf000], b'\xff' * 0x6000)
            with self.assertRaises(FileExistsError):
                images.flash_image(root, out)
            manifest['flash_files'] = {'0x0': 'vega_os.bin'}
            (root / 'flasher_args.json').write_text(json.dumps(manifest))
            with self.assertRaises(ValueError):
                images.flash_image(root, root / 'bad.bin')
            self.assertFalse((root / 'bad.bin').exists())

if __name__ == '__main__':
    unittest.main()
