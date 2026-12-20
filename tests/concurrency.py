"""Exercise explicit file concurrency, parallel decoding and deferred deletion."""

import re
import pathlib
import random
import struct
import subprocess
import sys
import tempfile
import hashlib


from legacy_options import retaining_options


# Run this isolated test suite and report failures.
def main():
    exe = str(pathlib.Path(sys.argv[1]).resolve())


    # Run the CLI and validate its exit status.
    def run(path, *arguments, expected=0):
        """Run the CLI and check its result without accepting silent failures."""
        result = subprocess.run(
            [exe, str(path), *retaining_options(arguments)], capture_output=True, text=True, timeout=90
        )
        assert result.returncode == expected, (result.stdout, result.stderr)
        return result.stdout

    with tempfile.TemporaryDirectory() as temporary:
        root = pathlib.Path(temporary)
        source = root / "source"
        source.mkdir()
        rng = random.Random(19)
        originals = {}
        for index in range(4):
            pixel_bytes = rng.randbytes(9 * 1024 * 1024)
            header = (
                b"LUCAM-RECORDER" + struct.pack("<7I", 0, 0, 0, 1024, 1024, 8, 9)
            ).ljust(178, b"\x00")
            data = header + pixel_bytes
            path = source / f"frame_{index}.ser"
            path.write_bytes(data)
            originals[path.name] = hashlib.sha256(data).digest()
        run(source, "-c", "--threads=4", "--file-jobs=2", "--profile", "--progress=1")
        for job_count in [1, 2, 4]:
            output = root / f"jobs_{job_count}"
            output.mkdir()
            for archive in source.glob("*.az"):
                (output / archive.name).write_bytes(archive.read_bytes())
            text = run(
                output,
                "-d",
                "--threads=4",
                f"--file-jobs={job_count}",
                "--profile",
                "--delete=deferred",
                "--check=quick",
                "--progress=1",
            )
            assert "PROFILE " in text and "file jobs:" in text
            io_rows = [line for line in text.splitlines() if line.startswith("PROFILE_IO ")]
            wait_rows = [line for line in text.splitlines() if line.startswith("PROFILE_WAIT ")]
            assert len(wait_rows) == 4
            for category in ["metadata", "sample", "index", "blocks", "hash_pass"]:
                assert any(f"kind={category} " in line for line in io_rows), category
            assert sum("source=readback kind=hash_pass " in line for line in io_rows) == 4
            for line in io_rows:
                fields = dict(re.findall(r"(\w+)=([0-9.e+-]+)(?: |$)", line))
                assert int(fields["calls"]) > 0
                assert int(fields["seeks"]) <= int(fields["calls"])
                assert all(float(fields[key]) >= 0 for key in
                           ["alloc_s", "seek_s", "io_s", "max_io_s"])
                assert float(fields["max_io_s"]) <= float(fields["io_s"]) * 1.0001
                assert int(fields["max_offset_bytes"]) >= 0
                assert int(fields["max_size_bytes"]) > 0
            block_calls = [int(re.search(r" calls=(\d+)", line).group(1))
                           for line in io_rows if "source=input kind=blocks " in line]
            consumer_calls = [int(line.rsplit("consumer_calls=", 1)[1]) for line in wait_rows]
            assert len(block_calls) == 4
            assert sorted(block_calls) == sorted(2 * count for count in consumer_calls)
            assert all(count >= 3 for count in consumer_calls)
            assert not list(output.glob("*.az"))
            assert not list(output.glob(".astrozip-*.tmp"))
            for name, digest in originals.items():
                assert hashlib.sha256((output / name).read_bytes()).digest() == digest
        run(source, "-c", "--file-jobs=0", expected=1)
        run(source, "-c", "--file-jobs=65", expected=1)
    print(
        "PASS independent file jobs, parallel blocks, profile and deferred archive deletion"
    )


if __name__ == "__main__":
    main()
