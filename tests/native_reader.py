"""Verify real decompression backends, random reads, deletion and corruption guards."""

import hashlib
import pathlib
import random
import struct
import subprocess
import sys
import tempfile

from legacy_options import retaining_options


# Execute a command with explicit text decoding and report unexpected status.
def run(executable, path, *options, expected=0):
    result = subprocess.run([executable, str(path), *retaining_options(options)], capture_output=True,
                            text=True, encoding="utf-8", input="y\n", timeout=90)
    assert result.returncode == expected, (result.stdout, result.stderr)
    return result.stdout


# Restore identical multi-block fixtures with every supported backend.
def main():
    executable = str(pathlib.Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as temporary:
        root = pathlib.Path(temporary) / "native é 天文"
        root.mkdir()
        source = root / "source.ser"
        header = (b"LUCAM-RECORDER" + struct.pack("<7I", 0, 0, 0, 1024, 1024, 8, 9)).ljust(178, b"\0")
        original = header + random.Random(92).randbytes(9 * 1024 * 1024)
        source.write_bytes(original)
        run(executable, source, "-c", "--threads=2", "--progress=0")
        archive_bytes = source.with_suffix(".ser.az").read_bytes()
        for backend in ["stream", "native", "native-sequential"]:
            case_dir = root / backend
            case_dir.mkdir()
            archive = case_dir / "copy.ser.az"
            archive.write_bytes(archive_bytes)
            second_archive = case_dir / "second.ser.az"
            second_archive.write_bytes(archive_bytes)
            text = run(executable, case_dir, "-d", f"--reader={backend}", "--threads=4",
                       "--profile", "--delete=deferred", "--check=quick", "--progress=0")
            assert f"Reader: {backend} " in text
            assert "source=readback kind=hash_pass" in text
            restored = case_dir / "copy.ser"
            assert restored.read_bytes() == original and not archive.exists()
            assert (case_dir / "second.ser").read_bytes() == original and not second_archive.exists()
            archive.write_bytes(archive_bytes)
            # A paired Full check exercises random partner reads and conditional deletion.
            run(executable, archive, "-d", f"--reader={backend}", "--check=full",
                "--delete=deferred", "--progress=0")
            assert not archive.exists() and restored.read_bytes() == original
            restored.unlink()
            broken = bytearray(archive_bytes)
            broken[len(broken) // 2] ^= 1
            archive.write_bytes(broken)
            before = hashlib.sha256(archive.read_bytes()).digest()
            result = subprocess.run([executable, str(archive), "-d", f"--reader={backend}",
                                     "--delete=deferred", "--progress=0"], capture_output=True, timeout=90)
            assert result.returncode != 0
            assert archive.exists() and hashlib.sha256(archive.read_bytes()).digest() == before
            assert not restored.exists() and not list(case_dir.glob(".astrozip-*.tmp"))
        run(executable, source, "-d", "--reader=unknown", expected=1)
        run(executable, source, "-c", "--reader=native", expected=1)
    print("PASS stream/native decompression, Full pairs, persisted-byte readback and corruption/deletion guards")


if __name__ == "__main__":
    main()
