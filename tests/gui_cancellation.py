"""Exercise the GUI's Windows named-event cancellation against the real CLI."""
import ctypes
from ctypes import wintypes
import hashlib
import pathlib
import random
import struct
import subprocess
import sys
import tempfile
import time
import uuid


# Create an isolated event and assert pre-start and in-flight cancellation preserves source bytes.
def main():
    if sys.platform != "win32":
        print("SKIP Windows named-event cancellation")
        return
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.CreateEventW.argtypes = [ctypes.c_void_p, wintypes.BOOL, wintypes.BOOL, wintypes.LPCWSTR]
    kernel.CreateEventW.restype = wintypes.HANDLE
    kernel.SetEvent.argtypes = [wintypes.HANDLE]
    kernel.SetEvent.restype = wintypes.BOOL
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel.CloseHandle.restype = wintypes.BOOL
    executable = str(pathlib.Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as temporary:
        root = pathlib.Path(temporary) / "中文 data & spaces"
        root.mkdir()
        source = root / "sample.ser"
        width, height, frames = 1024, 1024, 32
        header = b"LUCAM-RECORDER\0" + struct.pack("<7I", 0, 0, 1, width, height, 8, frames)
        data = header.ljust(178, b"\0") + random.Random(927).randbytes(width * height * frames)
        source.write_bytes(data)
        expected = hashlib.sha256(data).digest()
        for pre_signalled in (True, False):
            event_name = "Local\\AstroZip.GUI." + str(uuid.uuid4())
            handle = kernel.CreateEventW(None, True, pre_signalled, event_name)
            assert handle, ctypes.get_last_error()
            process = None
            try:
                process = subprocess.Popen(
                    [executable, str(source), "-c", "--delete=deferred", "--threads=2",
                     "--file-jobs=1", "--progress=0", "--gui-cancel-event=" + event_name],
                    stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                )
                if not pre_signalled:
                    deadline = time.monotonic() + 30
                    while process.poll() is None and time.monotonic() < deadline:
                        if list(root.glob(".astrozip-*.tmp")):
                            break
                        time.sleep(0.005)
                    assert process.poll() is None, "Conversion finished before in-flight cancellation"
                    assert list(root.glob(".astrozip-*.tmp")), "No in-flight temporary output observed"
                    assert kernel.SetEvent(handle), ctypes.get_last_error()
                output, errors = process.communicate(timeout=90)
                assert process.returncode == 2, (process.returncode, output, errors)
                assert source.exists() and hashlib.sha256(source.read_bytes()).digest() == expected
                assert not list(root.glob(".astrozip-*.tmp"))
                assert not source.with_suffix(".ser.az").exists()
            finally:
                if process is not None and process.poll() is None:
                    kernel.SetEvent(handle)
                    try:
                        process.communicate(input=b"n\n", timeout=90)
                    except subprocess.TimeoutExpired:
                        process.kill()  # Test harness only: never used by the GUI.
                        process.communicate()
                kernel.CloseHandle(handle)
        missing = subprocess.run(
            [executable, str(source), "-c", "--gui-cancel-event=Local\\AstroZip.GUI.missing-" + str(uuid.uuid4())],
            capture_output=True, timeout=30,
        )
        assert missing.returncode != 0 and source.exists()
    print("PASS GUI event cancellation, Unicode argument paths, source retention and temporary cleanup")


if __name__ == "__main__":
    main()
