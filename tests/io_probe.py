"""Verify backend equivalence, archive range coverage and read-only probe behavior."""

import hashlib
import pathlib
import random
import re
import struct
import subprocess
import sys
import tempfile


from legacy_options import retaining_options


# Run one command with explicit UTF-8 output and a bounded execution time.
def run(arguments, expected=0):
    result = subprocess.run(retaining_options(arguments), capture_output=True, text=True, encoding="utf-8", timeout=90)
    assert result.returncode == expected, (result.stdout, result.stderr)
    return result.stdout


# Check content, timestamps and directory entries before and after each read-only test.
def main():
    compressor, probe = [str(pathlib.Path(p).resolve()) for p in sys.argv[1:3]]
    with tempfile.TemporaryDirectory() as temporary:
        root = pathlib.Path(temporary) / "天文 é"
        root.mkdir()
        raw = root / "sample.ser"
        pixels = random.Random(71).randbytes(9 * 1024 * 1024)
        header = (b"LUCAM-RECORDER" + struct.pack("<7I", 0, 0, 0, 1024, 1024, 8, 9)).ljust(178, b"\0")
        raw.write_bytes(header + pixels)
        run([compressor, str(raw), "-c", "--threads=2", "--progress=0"])
        archive = raw.with_suffix(".ser.az")
        before = {p.name: (p.stat().st_mtime_ns, hashlib.sha256(p.read_bytes()).digest())
                  for p in root.iterdir()}
        text = run([probe, str(root), "1", "2"])
        rows = [line for line in text.splitlines() if line.startswith("IO_PROBE file=")]
        assert len(rows) == 12
        assert "IO_PROBE_PASS " in text and "full_digest_match=true" in text
        for backend in ["ifstream", "native", "native_sequential"]:
            assert sum(f" backend={backend} " in row for row in rows) == 4
        assert sum(" pattern=archive_ranges " in row for row in rows) == 6
        sequential_calls = [int(re.search(r" calls=(\d+)", row).group(1)) for row in rows
                            if " pattern=sequential_4MiB " in row]
        block_calls = [int(re.search(r" calls=(\d+)", row).group(1)) for row in rows
                       if " pattern=archive_ranges " in row]
        assert len(set(sequential_calls)) == 1 and len(set(block_calls)) == 1
        assert block_calls[0] > sequential_calls[0]
        after = {p.name: (p.stat().st_mtime_ns, hashlib.sha256(p.read_bytes()).digest())
                 for p in root.iterdir()}
        assert before == after
        assert "full_digest_match=true" in run([probe, str(raw), "1", "1"])
        run([probe, str(root), "0"], expected=1)
        run([probe, str(root), "2junk"], expected=1)
        run([probe, str(root), "1", "5"], expected=1)
        run([probe, str(root / "missing")], expected=1)
        bad = bytearray(archive.read_bytes())
        bad[-170] ^= 1
        broken = root / "broken.az"
        broken.write_bytes(bad)
        result = subprocess.run([probe, str(broken), "1", "1"], capture_output=True, timeout=90)
        assert result.returncode != 0
    print("PASS read-only I/O probe, full digest agreement, Unicode paths and range/argument guards")


if __name__ == "__main__":
    main()
