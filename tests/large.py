"""Opt-in >4 GiB test. Requires 5 GiB of free space."""

import struct, subprocess, sys, tempfile, hashlib
from pathlib import Path


# Run this isolated test suite and report failures.
def main():
    with tempfile.TemporaryDirectory() as d:
        src = Path(d) / "large.ser"
        h = b"LUCAM-RECORDER" + struct.pack("<7I", 0, 0, 0, 4096, 4096, 16, 129)
        with src.open("wb") as f:
            f.write(h.ljust(178, b"\x00"))
            f.seek(178 + 4096 * 4096 * 2 * 129 - 5)
            f.write(b"final")


        # Run this isolated test suite and report failures.
        def digest():
            with src.open("rb") as f:
                return hashlib.file_digest(f, "sha256").digest()

        expected = digest()
        print(src.stat().st_size, "bytes", flush=True)
        for op in ["-c", "-d"]:
            subprocess.run(
                [sys.argv[1], d, op, "--delete", "--threads=4", "--memory=256M"],
                check=True,
            )
        assert expected == digest()
        print("PASS >4 GiB SHA256 round trip")


if __name__ == "__main__":
    main()
