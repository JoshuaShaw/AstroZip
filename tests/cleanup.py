"""Verify cleanup retains unmatched/unsafe files and always reports their exact paths."""
import os
import pathlib
import random
import struct
import subprocess
import sys
import tempfile


# Run the real executable and retain stdout even when cleanup refuses to delete.
def run(executable, path, *options, expected=0, reply="y\n"):
    result = subprocess.run([executable, str(path), *options], input=reply,
                            capture_output=True, text=True, encoding="utf-8", timeout=90)
    assert result.returncode == expected, (result.returncode, result.stdout, result.stderr)
    return result.stdout


# Build real matching archives, then exercise both deletion directions and failure guards.
def main():
    executable = str(pathlib.Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as temporary:
        root = pathlib.Path(temporary) / "cleanup 中文"
        root.mkdir()
        header = (b"LUCAM-RECORDER" + struct.pack("<7I", 0, 0, 0, 256, 256, 8, 1)).ljust(178, b"\0")
        original = header + random.Random(851).randbytes(256 * 256)
        source = root / "paired.ser"
        source.write_bytes(original)
        archive = source.with_suffix(".ser.az")
        run(executable, source, "-c", "--keep")
        archive_bytes = archive.read_bytes()
        orphan = root / "unpaired.ser"
        orphan.write_bytes(original)
        other = root / "notes.txt"
        other.write_text("keep me")
        missing_raw = root / "archive-only.ser.az"
        missing_raw.write_bytes(archive_bytes)

        text = run(executable, root, "--clean=compressed", "--check=full", "--dry-run")
        tail = text.split("=== CLEANUP RETAINED / NOT PROCESSED ===")[1]
        for path in (archive, orphan, other, missing_raw):
            assert str(path) in tail, (path, text)
        assert "Preview only" in tail and "Matching original / restored file missing" in tail
        assert archive.read_bytes() == archive_bytes and source.read_bytes() == original

        # A declined final deletion prompt retains both sides and produces a final list.
        text = run(executable, source, "--clean=compressed", "--check=full", expected=2, reply="n\n")
        assert str(archive) in text.split("CLEANUP_RETAINED:")[1]
        assert source.exists() and archive.exists()

        # Any full-verification failure stops the batch before even good pairs are deleted.
        changed = bytearray(original)
        changed[4096] ^= 1
        source.write_bytes(changed)
        text = run(executable, root, "--clean=original", "--check=full", expected=6)
        assert "Verification failed:" in text and str(source) in text
        assert source.read_bytes() == changed and archive.read_bytes() == archive_bytes
        source.write_bytes(original)

        # Read-only deletion is refused and identified explicitly.
        source.chmod(0o444)
        try:
            text = run(executable, source, "--clean=original", "--check=full", expected=5)
            assert "Read-only source retained" in text and "RETAINED " + str(source) in text
            assert source.exists() and archive.exists()
        finally:
            source.chmod(0o644)

        text = run(executable, root, "--clean=compressed", "--check=full")
        tail = text.split("=== CLEANUP RETAINED / NOT PROCESSED ===")[1]
        assert not archive.exists() and source.read_bytes() == original
        assert "RETAINED " + str(archive) + " |" not in tail
        assert missing_raw.exists() and orphan.exists() and other.exists()
        assert "1/1 CLEANED " in text

        # Archive selected directly must still register the actual raw deletion target.
        archive.write_bytes(archive_bytes)
        text = run(executable, archive, "--clean=original", "--check=full")
        assert not source.exists() and archive.read_bytes() == archive_bytes
        assert "CLEANUP_RETAINED: 0" in text

        # Cancellation while awaiting confirmation must print the final retained inventory.
        run(executable, archive, "-d", "--keep")
        process = subprocess.Popen([executable, str(root), "--clean=original", "--check=full"],
                                   stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                   stderr=subprocess.PIPE, text=True, encoding="utf-8")
        text, error = process.communicate("n\n", timeout=90)
        assert process.returncode == 2, (text, error)
        assert "=== END CLEANUP RETAINED LIST ===" in text
        assert source.exists() and archive.exists()
    print("PASS cleanup directions, full mismatch, read-only, preview, decline and retained-path summaries")


if __name__ == "__main__":
    main()
