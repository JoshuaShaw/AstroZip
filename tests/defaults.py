"""Exercise requested defaults directly, without the legacy fixture-retention helper."""

import pathlib
import random
import struct
import subprocess
import sys
import tempfile


# Invoke the CLI with exactly the requested options, preserving failures and output.
def run(executable, path, *options, expected=0, reply=""):
    result = subprocess.run([executable, str(path), *options], capture_output=True,
                            text=True, encoding="utf-8", input=reply, timeout=90)
    assert result.returncode == expected, (result.returncode, result.stdout, result.stderr)
    return result.stdout


# Check deferred deletion, Quick selection, native reader default and explicit retention.
def main():
    executable = str(pathlib.Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as temporary:
        root = pathlib.Path(temporary)
        header = (b"LUCAM-RECORDER" + struct.pack("<7I", 0, 0, 0, 1024, 1024, 8, 1)).ljust(178, b"\0")
        original = header + random.Random(481).randbytes(1024 * 1024)
        case = root / "default"
        case.mkdir()
        source = case / "image.ser"
        source.write_bytes(original)
        archive = source.with_suffix(".ser.az")
        text = run(executable, case, "-c", f"--log={root / 'compress.log'}")
        assert "requested level: 0" in text and "deleted: 1  errors: 0" in text
        assert not source.exists() and archive.exists()
        archive_bytes = archive.read_bytes()
        text = run(executable, case, "-d")
        assert "Reader: native-sequential " in text and "Writer: stream" in text
        assert "deleted: 1  errors: 0" in text
        assert source.read_bytes() == original and not archive.exists()

        # Default conversion deletion must remain deferred when any file fails.
        archive.write_bytes(archive_bytes)
        source.unlink()
        broken = bytearray(archive_bytes)
        broken[len(broken) // 2] ^= 1
        (case / "broken.ser.az").write_bytes(broken)
        run(executable, case, "-d", expected=6)
        assert archive.read_bytes() == archive_bytes
        assert (case / "broken.ser.az").read_bytes() == broken
        assert source.read_bytes() == original
        (case / "broken.ser.az").unlink()
        archive.unlink()

        text = run(executable, source, "-c", "--keep")
        assert "deleted: 0" in text and source.exists() and archive.exists()
        # Byte 4096 is outside the deterministic sample ranges in this fixture.
        changed = bytearray(original)
        changed[4096] ^= 1
        source.write_bytes(changed)
        text = run(executable, source, "-c", reply="y\nn\n", expected=2)
        assert "SAMPLED " in text and "sampled deletion" in text
        assert source.read_bytes() == changed and archive.read_bytes() == archive_bytes
        run(executable, source, "-c", "--check=full", reply="y\n", expected=6)
        assert source.read_bytes() == changed
        # Cleaning also defaults to Quick, and cancelling must retain both members.
        text = run(executable, case, "--clean=compressed", reply="n\n", expected=2)
        assert "SAMPLED " in text
        assert source.exists() and archive.exists()
        source.write_bytes(original)
        run(executable, archive, "--verify")
        assert archive.exists() and source.read_bytes() == original
        for options in [("--keep", "--delete"), ("--delete=immediate", "--keep")]:
            run(executable, case, "-c", *options, expected=1)
        run(executable, case, "--clean=original", "--keep", expected=1)
        run(executable, archive, "--verify", "--delete", expected=1)
        source.unlink()
        text = run(executable, archive, "-d", "--keep", "--reader=stream")
        assert "Reader: stream " in text and "deleted: 0" in text
        assert archive.read_bytes() == archive_bytes and source.read_bytes() == original
        assert not list(case.glob(".astrozip-*.tmp"))
    print("PASS default deferred deletion, Quick checks, native-sequential decode, --keep and failure guards")


if __name__ == "__main__":
    main()
