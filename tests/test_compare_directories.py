"""Run the PowerShell directory comparison tests when pwsh is available."""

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
        def compare(expected, report=None):
            arguments = [
                powershell,
                "-NoProfile",
                "-NonInteractive",
                "-ExecutionPolicy",
                "Bypass",
                "-File",
                str(script),
                "-original_dir",
                str(original),
                "-restored_dir",
                str(restored),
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
        compare(0)
    print("PASS directory comparison content, structure, Unicode and report guards")


if __name__ == "__main__":
    main()
