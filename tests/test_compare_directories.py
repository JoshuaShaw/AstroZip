"""Run the PowerShell directory comparison tests when pwsh is available."""

import ctypes
from ctypes import wintypes
import pathlib
import shutil
import subprocess
import tempfile
import sys


# Run this isolated test suite and report failures.
def main():
    powershell = sys.argv[1] if len(sys.argv) > 1 else shutil.which("pwsh")
    if powershell is None:
        raise SystemExit("pwsh is required for this test")
    script = (
        pathlib.Path(__file__).resolve().parents[1]
        / "tools"
        / "compare_directories.ps1"
    )
    with tempfile.TemporaryDirectory() as directory:
        root = pathlib.Path(directory)
        original = root / "original"
        restored = root / "restored"
        original.mkdir()
        restored.mkdir()
        (original / "empty").mkdir()
        (original / "中文.bin").write_bytes(b"abc")
        (original / ".hidden").write_bytes(b"hidden")
        shutil.copytree(original, restored, dirs_exist_ok=True)


        # Run this isolated test suite and report failures.
        def compare(expected, report=None, original_path=None, restored_path=None):
            arguments = [
                powershell,
                "-NoProfile",
                "-NonInteractive",
                "-ExecutionPolicy",
                "Bypass",
                "-File",
                str(script),
                "-original_dir",
                str(original if original_path is None else original_path),
                "-restored_dir",
                str(restored if restored_path is None else restored_path),
            ]
            if report is not None:
                arguments += ["-report_path", str(report)]
            # PowerShell 7 writes redirected text as UTF-8; never use the
            # Windows locale default (often GBK) to decode its output.
            result = subprocess.run(
                arguments, capture_output=True, text=True, encoding="utf-8"
            )
            assert result.returncode == expected, (
                f"Expected exit {expected}, got {result.returncode}\n"
                f"stdout:\n{result.stdout}\nstderr:\n{result.stderr}"
            )

        compare(0)
        report = root / "result.csv"
        compare(0, report)
        assert report.exists()
        compare(2, report)
        (restored / "中文.bin").write_bytes(b"abd")
        compare(1)
        (restored / "中文.bin").write_bytes(b"abc")
        (restored / "empty").rmdir()
        compare(1)
        (restored / "empty").mkdir()
        (restored / "extra").write_bytes(b"extra")
        compare(1)
        (restored / "extra").unlink()
        (restored / ".hidden").unlink()
        compare(1)
        (restored / ".hidden").write_bytes(b"hidden")
        compare(2, original / "bad.csv")
        assert not (original / "bad.csv").exists(), "Report guard wrote inside original"
        compare(2, restored / "bad.csv")
        assert not (restored / "bad.csv").exists(), "Report guard wrote inside restored"
        compare(2, original_path=original, restored_path=original)
        compare(2, restored_path=original / "empty")
        if sys.platform == "win32":
            kernel = ctypes.WinDLL("kernel32", use_last_error=True)
            # Independently ask Windows for both spellings; do not duplicate the
            # PowerShell canonicalization implementation in the test.
            for function_name in ("GetLongPathNameW", "GetShortPathNameW"):
                function = getattr(kernel, function_name)
                function.argtypes = [wintypes.LPCWSTR, wintypes.LPWSTR, wintypes.DWORD]
                function.restype = wintypes.DWORD
            long_buffer = ctypes.create_unicode_buffer(32768)
            short_buffer = ctypes.create_unicode_buffer(32768)
            assert kernel.GetLongPathNameW(str(original), long_buffer, len(long_buffer))
            short_length = kernel.GetShortPathNameW(str(original), short_buffer, len(short_buffer))
            if short_length and short_length < len(short_buffer):
                short_original = pathlib.Path(short_buffer.value)
                long_original = pathlib.Path(long_buffer.value)
                compare(2, short_original / "alias-short.csv", original_path=long_original)
                compare(2, long_original / "alias-long.csv", original_path=short_original)
                compare(2, original_path=long_original, restored_path=short_original)
                assert not (original / "alias-short.csv").exists()
                assert not (original / "alias-long.csv").exists()
        compare(0)
    print("PASS directory comparison content, structure, Unicode and report guards")


if __name__ == "__main__":
    main()
