"""Drive the native Windows GUI by window messages, without mouse/keyboard automation."""
import ctypes
from ctypes import wintypes
import pathlib
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import time

# Win32 messages and private control IDs exercised through the actual built interface.
WM_COMMAND = 0x0111
WM_CLOSE = 0x0010
BM_SETCHECK = 0x00F1
CB_SETCURSEL = 0x014E
PATH_EDIT = 101
OPERATION_COMBO = 104
DELETE_CHECK = 106
START_BUTTON = 112
STATUS_LABEL = 118
PERCENT_LABEL = 120
AUTO_CLOSE_CHECK = 121
IDNO = 7


# Find a predicate result while checking for unexpected GUI process termination.
def wait_for(process, predicate, description, timeout=45):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise AssertionError(f"GUI exited ({process.returncode}) while {description}")
        result = predicate()
        if result:
            return result
        time.sleep(0.02)
    raise AssertionError(f"Timed out while {description}")


# Exercise real GUI-to-CLI pipes, Unicode paths, retained round trips and a declined prompt.
def main():
    if sys.platform != "win32":
        print("SKIP Windows GUI smoke test")
        return
    user = ctypes.WinDLL("user32", use_last_error=True)
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    user.EnumWindows.argtypes = [callback_type, wintypes.LPARAM]
    user.EnumWindows.restype = wintypes.BOOL
    user.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user.GetWindowThreadProcessId.restype = wintypes.DWORD
    user.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user.GetClassNameW.restype = ctypes.c_int
    user.GetDlgItem.argtypes = [wintypes.HWND, ctypes.c_int]
    user.GetDlgItem.restype = wintypes.HWND
    user.GetWindowRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
    user.GetWindowRect.restype = wintypes.BOOL
    user.GetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int]
    user.GetWindowLongW.restype = wintypes.LONG
    user.IsWindowVisible.argtypes = [wintypes.HWND]
    user.IsWindowVisible.restype = wintypes.BOOL
    user.IsWindowEnabled.argtypes = [wintypes.HWND]
    user.IsWindowEnabled.restype = wintypes.BOOL
    user.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user.GetWindowTextW.restype = ctypes.c_int
    user.SetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPCWSTR]
    user.SetWindowTextW.restype = wintypes.BOOL
    user.SendMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    user.SendMessageW.restype = ctypes.c_ssize_t
    user.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    user.PostMessageW.restype = wintypes.BOOL
    executable = str(pathlib.Path(sys.argv[1]).resolve())

    # Match a top-level window by owning PID and class, not by translated caption.
    def find_window(process, class_name):
        found = []

        @callback_type
        def visit(handle, _):
            owner = wintypes.DWORD()
            user.GetWindowThreadProcessId(handle, ctypes.byref(owner))
            name = ctypes.create_unicode_buffer(256)
            user.GetClassNameW(handle, name, len(name))
            if owner.value == process.pid and name.value == class_name:
                found.append(handle)
            return True

        user.EnumWindows(visit, 0)
        return found[0] if found else None

    # Read the entire short status string from a GUI control.
    def get_text(handle):
        buffer = ctypes.create_unicode_buffer(4096)
        user.SendMessageW(handle, 0x000D, len(buffer), ctypes.cast(buffer, ctypes.c_void_p).value)
        return buffer.value

    with tempfile.TemporaryDirectory() as temporary:
        root = pathlib.Path(temporary) / "中文 capture & spaces"
        root.mkdir()
        source = root / "sample.ser"
        header = b"LUCAM-RECORDER\0" + struct.pack("<7I", 0, 0, 1, 32, 32, 8, 8)
        data = header.ljust(178, b"\0") + random.Random(41).randbytes(32 * 32 * 8)
        source.write_bytes(data)
        process = subprocess.Popen([executable, "--compress", str(source)])
        window = None
        try:
            window = wait_for(process, lambda: find_window(process, "AstroZip.Gui.1"), "opening GUI")
            # EnumWindows can see the parent before WM_CREATE creates its children.
            # Wait for all required controls and ShowWindow, rather than assuming
            # that finding a top-level HWND means initialization has completed.
            def initialized_controls():
                identifiers = (PATH_EDIT, STATUS_LABEL, DELETE_CHECK, OPERATION_COMBO)
                controls = tuple(user.GetDlgItem(window, identifier) for identifier in identifiers)
                start = user.GetDlgItem(window, START_BUTTON)
                if (all(controls) and start and user.IsWindowVisible(window)
                        and user.IsWindowEnabled(start)):
                    return controls
                return None

            path_edit, status, delete, operation = wait_for(
                process, initialized_controls, "waiting for GUI controls to initialize")
            assert user.GetDlgItem(window, 102), "Unified file/folder chooser is missing"
            assert not user.GetDlgItem(window, 103), "Separate folder button must not be present"
            log_bounds, menu_bounds = wintypes.RECT(), wintypes.RECT()
            assert user.GetWindowRect(user.GetDlgItem(window, 117), ctypes.byref(log_bounds))
            assert user.GetWindowRect(user.GetDlgItem(window, START_BUTTON), ctypes.byref(menu_bounds))
            assert log_bounds.bottom <= menu_bounds.top, "Log must not overlap bottom Start/Cancel buttons"
            assert get_text(path_edit) == str(source)
            assert not source.with_suffix(".ser.az").exists(), "Explorer launch must not auto-run"
            user.SendMessageW(delete, BM_SETCHECK, 0, 0)
            auto_close = user.GetDlgItem(window, AUTO_CLOSE_CHECK)
            assert auto_close, "Close-on-success option is missing"
            assert user.SendMessageW(auto_close, 0x00F0, 0, 0) == 1
            user.SendMessageW(auto_close, BM_SETCHECK, 0, 0)
            user.PostMessageW(window, WM_COMMAND, START_BUTTON, 0)
            wait_for(process, lambda: "exit code 0" in get_text(status), "compressing through GUI")
            assert get_text(user.GetDlgItem(window, PERCENT_LABEL)) == "100.0%"
            bar = user.GetDlgItem(window, 119)
            assert user.SendMessageW(bar, 0x0408, 0, 0) == 1000, "Successful bar must be full"
            assert not (user.GetWindowLongW(bar, -16) & 0x0008), "Marquee style must be removed"

            archive = source.with_suffix(".ser.az")
            archive_bytes = archive.read_bytes()
            assert source.read_bytes() == data

            # A declined prompt must keep the window even with automatic closing enabled.
            user.SendMessageW(auto_close, BM_SETCHECK, 1, 0)
            # Existing-pair questions arrive without a newline; the UI must still show them.
            user.PostMessageW(window, WM_COMMAND, START_BUTTON, 0)
            # A dialog HWND can also appear before its buttons are ready.
            def initialized_question():
                dialog = find_window(process, "#32770")
                button = user.GetDlgItem(dialog, IDNO) if dialog else None
                return dialog if (button and user.IsWindowVisible(dialog)
                                  and user.IsWindowEnabled(button)) else None

            question = wait_for(process, initialized_question, "receiving CLI prompt")
            assert user.PostMessageW(question, WM_COMMAND, IDNO, 0)
            wait_for(process, lambda: "exit code 2" in get_text(status), "declining CLI prompt")
            assert source.read_bytes() == data and archive.read_bytes() == archive_bytes
            user.SendMessageW(auto_close, BM_SETCHECK, 0, 0)

            restored = root / "restore"
            restored.mkdir()
            copied_archive = restored / archive.name
            shutil.copyfile(archive, copied_archive)
            path_buffer = ctypes.create_unicode_buffer(str(copied_archive))
            assert user.SendMessageW(path_edit, 0x000C, 0,
                                     ctypes.cast(path_buffer, ctypes.c_void_p).value)
            user.SendMessageW(operation, CB_SETCURSEL, 1, 0)
            user.PostMessageW(window, WM_COMMAND, START_BUTTON, 0)
            wait_for(process, lambda: "exit code 0" in get_text(status), "decompressing through GUI")
            assert (restored / source.name).read_bytes() == data
            assert copied_archive.read_bytes() == archive_bytes
            assert not list(root.rglob(".astrozip-*.tmp"))
            user.PostMessageW(window, WM_CLOSE, 0, 0)
            assert process.wait(timeout=15) == 0
        finally:
            if process.poll() is None:
                question = find_window(process, "#32770")
                if question:
                    user.PostMessageW(question, WM_COMMAND, IDNO, 0)
                if window:
                    user.PostMessageW(window, WM_CLOSE, 0, 0)
                try:
                    process.wait(timeout=15)
                except subprocess.TimeoutExpired:
                    process.kill()  # Test cleanup only; GUI cancellation never uses this.
                    process.wait(timeout=15)
    # Explicit Start verbs must run automatically, while preserving the existing core checks.
    with tempfile.TemporaryDirectory() as temporary:
        source = pathlib.Path(temporary) / "auto start.ser"
        header = b"LUCAM-RECORDER\0" + struct.pack("<7I", 0, 0, 1, 32, 32, 8, 8)
        data = header.ljust(178, b"\0") + random.Random(52).randbytes(32 * 32 * 8)
        source.write_bytes(data)
        archive = source.with_suffix(".ser.az")
        for operation_name, input_path in (("--compress", source), ("--decompress", archive)):
            process = subprocess.Popen([executable, "--start", operation_name, str(input_path)])
            try:
                assert process.wait(timeout=45) == 0, "Successful automatic run must close its GUI"
                assert not input_path.exists(), "Default deferred deletion did not finish"
            finally:
                if process.poll() is None:
                    window = find_window(process, "AstroZip.Gui.1")
                    if window:
                        user.PostMessageW(window, WM_CLOSE, 0, 0)
                    try:
                        process.wait(timeout=10)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait(timeout=10)
        assert source.read_bytes() == data
        assert not archive.exists()
    # A failing run must stay visible even though close-on-success is checked by default.
    with tempfile.TemporaryDirectory() as temporary:
        bad_archive = pathlib.Path(temporary) / "broken.ser.az"
        bad_archive.write_bytes(b"not an AstroZip archive")
        process = subprocess.Popen([executable, "--start", "--decompress", str(bad_archive)])
        window = None
        try:
            window = wait_for(process, lambda: find_window(process, "AstroZip.Gui.1"), "opening failure GUI")
            def failure_visible():
                label = user.GetDlgItem(window, STATUS_LABEL)
                return label and "Failed" in get_text(label)
            wait_for(process, failure_visible, "keeping failed run visible")
            assert process.poll() is None
            assert bad_archive.exists(), "Failed archive must be retained"
            assert user.SendMessageW(user.GetDlgItem(window, AUTO_CLOSE_CHECK), 0x00F0, 0, 0) == 1
            assert not (user.GetWindowLongW(user.GetDlgItem(window, 119), -16) & 0x0008)
            user.PostMessageW(window, WM_CLOSE, 0, 0)
            assert process.wait(timeout=15) == 0
        finally:
            if process.poll() is None:
                if window:
                    user.PostMessageW(window, WM_CLOSE, 0, 0)
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait(timeout=10)
    print("PASS GUI Unicode round trip, prompt decline, percentage, determinate bar, auto-close and failure retention")


if __name__ == "__main__":
    main()
