"""Exercise detection using tiny stand-ins and the real release layout."""
import hashlib
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from verify import RELEASE, check_install


class Detection(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name) / 'Test Sly 2 Ω'
        (self.root / 'bin').mkdir(parents=True)
        (self.root / RELEASE['stockMarker']).write_bytes(b'stock marker only')
        files = {}
        for name in RELEASE['required']:
            data = name.encode()
            (self.root / name).write_bytes(data)
            files[name] = dict(bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
        overlay = patch.dict(RELEASE['archive']['files'], files)
        overlay.start()
        self.addCleanup(overlay.stop)

    def test_complete_without_legacy_shortcuts(self):
        check_install(self.root)

    def test_missing_stock(self):
        (self.root / RELEASE['stockMarker']).unlink()
        with self.assertRaises(FileNotFoundError):
            check_install(self.root)

    def test_bad_payload(self):
        game = self.root / 'bin/Carmelita-Game.exe'
        game.write_bytes(b'X' * game.stat().st_size)
        with self.assertRaisesRegex(ValueError, 'SHA-256'):
            check_install(self.root)

    def test_missing_launcher(self):
        (self.root / 'Carmelita.exe').unlink()
        with self.assertRaises(FileNotFoundError):
            check_install(self.root)

    def test_link(self):
        exe = self.root / 'Carmelita.exe'
        exe.rename(self.root / 'saved')
        try:
            exe.symlink_to('saved')
        except OSError as error:
            self.skipTest(str(error))
        with self.assertRaisesRegex(ValueError, 'link'):
            check_install(self.root)


if __name__ == '__main__':
    unittest.main()
