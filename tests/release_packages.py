"""Release attachment validation: complete set, integrity, no accidental mixing."""
import hashlib
import importlib.util
from pathlib import Path
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('prepare_release',
    Path(__file__).resolve().parents[1] / 'tools/prepare_release.py')
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class ReleasePackages(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.inputs = self.root / 'input'
        self.inputs.mkdir()
        self.output = self.root / 'output'
        self.notes = self.root / 'notes.md'
        self.notes.write_text('Preview release\n', encoding='utf-8')
        self.names = ['AstroZip-1.4.0-preview.3' + suffix for suffix in
                      ('-windows-x64.zip', '-macos-arm64.zip', '-linux-x64.tar.gz', '-source.zip')]
        entries = []
        for index, name in enumerate(self.names):
            data = bytes([index]) * 20
            (self.inputs / name).write_bytes(data)
            entries.append(f'{hashlib.sha256(data).hexdigest()}  {name}\n')
        (self.inputs / 'SHA256SUMS.txt').write_text(''.join(entries))

    def prepare(self):
        module.prepare(self.inputs, self.output, '1.4.0-preview.3', self.notes)

    def test_complete(self):
        self.prepare()
        self.assertEqual(len(list(self.output.iterdir())), 6)
        for name in self.names:
            self.assertEqual((self.output / name).read_bytes(), (self.inputs / name).read_bytes())

    def test_corrupted(self):
        (self.inputs / self.names[0]).write_bytes(b'changed')
        with self.assertRaisesRegex(ValueError, 'Checksum mismatch'):
            self.prepare()
        self.assertFalse(self.output.exists())

    def test_missing_platform(self):
        (self.inputs / self.names[2]).unlink()
        with self.assertRaises(ValueError):
            self.prepare()

    def test_duplicate_archive(self):
        other = self.inputs / 'other'
        other.mkdir()
        (other / self.names[0]).write_bytes(b'different build')
        with self.assertRaisesRegex(ValueError, 'Duplicate'):
            self.prepare()

    def test_missing_hash(self):
        (self.inputs / 'SHA256SUMS.txt').write_text('')
        with self.assertRaisesRegex(ValueError, 'Checksums'):
            self.prepare()

    def test_existing_output(self):
        self.output.mkdir()
        with self.assertRaises(FileExistsError):
            self.prepare()


if __name__ == '__main__':
    unittest.main()
