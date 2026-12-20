"""Check orderly SIGINT cleanup for an in-flight conversion on POSIX."""
import hashlib
import pathlib
import random
import signal
import subprocess
import sys
import tempfile
import time


# Interrupt a generated conversion and verify original data and temporary cleanup.
def main():
    if sys.platform == "win32":
        print("SKIP POSIX signal test on Windows")
        return

    executable = str(pathlib.Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as temporary:
        root = pathlib.Path(temporary)
        rng = random.Random(91)
        data = b"LUCAM-RECORDER" + bytes.fromhex(
            "00000000000000000000000000040000000400000800000020000000"
        )
        data = data.ljust(178, b"\0") + rng.randbytes(32 * 1024 * 1024)
        source = root / "cancel.ser"
        source.write_bytes(data)
        expected = hashlib.sha256(data).digest()
        process = subprocess.Popen(
            [executable, str(root), "-c", "--threads=4", "--file-jobs=2", "--progress=0"],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        deadline = time.monotonic() + 10
        while process.poll() is None and time.monotonic() < deadline:
            if list(root.glob(".astrozip-*.tmp")):
                process.send_signal(signal.SIGINT)
                break
            time.sleep(0.002)
        output, errors = process.communicate(timeout=30)
        assert process.returncode == 2, (process.returncode, output, errors)
        assert hashlib.sha256(source.read_bytes()).digest() == expected
        assert not list(root.glob(".astrozip-*.tmp"))
        # Repeat cancellation on the native writer's actual decompression path.
        subprocess.run([executable, str(source), "-c", "--keep", "--threads=4", "--progress=0"],
                       capture_output=True, check=True, timeout=90)
        native_dir = root / "native"
        native_dir.mkdir()
        archive = native_dir / "cancel.ser.az"
        archive.write_bytes(source.with_suffix(".ser.az").read_bytes())
        archive_hash = hashlib.sha256(archive.read_bytes()).digest()
        process = subprocess.Popen(
            [executable, str(native_dir), "-d", "--writer=native", "--reader=native-sequential",
             "--delete=immediate", "--threads=4", "--file-jobs=2", "--progress=0"],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        deadline = time.monotonic() + 10
        while process.poll() is None and time.monotonic() < deadline:
            if list(native_dir.glob(".astrozip-*.tmp")):
                process.send_signal(signal.SIGINT)
                break
            time.sleep(0.002)
        output, errors = process.communicate(timeout=30)
        assert process.returncode == 2, (process.returncode, output, errors)
        assert archive.exists() and hashlib.sha256(archive.read_bytes()).digest() == archive_hash
        assert not list(native_dir.glob(".astrozip-*.tmp"))
        assert not (native_dir / "cancel.ser").exists()
        print("PASS orderly SIGINT and native-output cancellation preserve original and removes incomplete temporary output")


if __name__ == "__main__":
    main()
