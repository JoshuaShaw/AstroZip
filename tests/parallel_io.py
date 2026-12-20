"""Exercise parallel Full verification, native writes and per-file deletion guards."""

import hashlib
import pathlib
import random
import re
import struct
import subprocess
import sys
import tempfile

from legacy_options import retaining_options


# Run against generated test data and reject unexpected CLI outcomes.
def run(executable, path, *options, expected=0):
    result = subprocess.run([executable, str(path), *retaining_options(options)], capture_output=True,
                            text=True, encoding="utf-8", input="y\n", timeout=120)
    assert result.returncode == expected, (result.stdout, result.stderr)
    return result.stdout


# Cover both writer backends and immediate/deferred deletion with concurrent files.
def main():
    executable = str(pathlib.Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as temporary:
        root = pathlib.Path(temporary) / "parallel 天文 é"
        seed = root / "seed"
        seed.mkdir(parents=True)
        originals = {}
        archives = {}
        rng = random.Random(331)
        for index, frames in enumerate([9, 3]):
            header = (b"LUCAM-RECORDER" + struct.pack("<7I", 0, 0, 0, 1024, 1024, 8, frames)).ljust(178, b"\0")
            name = f"frame_{index}.ser"
            originals[name] = header + rng.randbytes(frames * 1024 * 1024)
            (seed / name).write_bytes(originals[name])
        text = run(executable, seed, "-c", "--threads=4", "--file-jobs=2", "--profile", "--progress=0")
        assert len(re.findall(r" full_verify=([0-9.e+-]+)s", text)) == 2
        assert all(float(value) > 0 for value in re.findall(r" full_verify=([0-9.e+-]+)s", text))
        for name in originals:
            archives[name] = (seed / f"{name}.az").read_bytes()
        # One shared source file must produce identical bytes for serial and parallel verification.
        source = seed / "frame_0.ser"
        archive = seed / "frame_0.ser.az"
        archive.unlink()
        run(executable, source, "-c", "--threads=1", "--progress=0")
        assert archive.read_bytes() == archives[source.name]
        archive.unlink()
        run(executable, source, "-c", "--threads=4", "--progress=0")
        assert archive.read_bytes() == archives[source.name]

        for writer in ["stream", "native"]:
            for reader in ["stream", "native-sequential"]:
                for deletion in ["immediate", "deferred"]:
                    case = root / f"{writer}-{reader}-{deletion}"
                    case.mkdir()
                    for name, content in archives.items():
                        (case / f"{name}.az").write_bytes(content)
                    text = run(executable, case, "-d", f"--writer={writer}", f"--reader={reader}",
                               f"--delete={deletion}", "--check=quick", "--threads=4",
                               "--file-jobs=2", "--profile", "--progress=0")
                    assert f"Writer: {writer}" in text
                    assert "deleted: 2  errors: 0" in text
                    assert not list(case.glob("*.az")) and not list(case.glob(".astrozip-*.tmp"))
                    for name, content in originals.items():
                        assert hashlib.sha256((case / name).read_bytes()).digest() == hashlib.sha256(content).digest()

        for deletion in ["immediate", "deferred"]:
            case = root / f"compress-{deletion}"
            case.mkdir()
            for name, content in originals.items():
                (case / name).write_bytes(content)
            text = run(executable, case, "-c", f"--delete={deletion}", "--check=quick",
                       "--threads=4", "--file-jobs=2", "--profile", "--progress=0")
            assert "deleted: 2  errors: 0" in text
            assert not list(case.glob("*.ser")) and len(list(case.glob("*.az"))) == 2
            run(executable, case, "-d", "--writer=native", "--reader=native-sequential",
                "--threads=4", "--file-jobs=2", "--progress=0")
            for name, content in originals.items():
                assert (case / name).read_bytes() == content

        for deletion in ["immediate", "deferred"]:
            case = root / f"damaged-{deletion}"
            case.mkdir()
            for index, (name, content) in enumerate(archives.items()):
                if index:
                    content = bytearray(content)
                    content[len(content) // 2] ^= 1
                (case / f"{name}.az").write_bytes(content)
            text = run(executable, case, "-d", "--writer=native", "--reader=native-sequential",
                       f"--delete={deletion}", "--check=quick", "--threads=4", "--file-jobs=2",
                       "--progress=0", expected=6)
            assert (case / "frame_1.ser.az").exists() and not (case / "frame_1.ser").exists()
            assert not list(case.glob(".astrozip-*.tmp"))
            if deletion == "deferred":
                assert len(list(case.glob("*.az"))) == 2
            else:
                assert (case / "frame_0.ser").read_bytes() == originals["frame_0.ser"]
                assert not (case / "frame_0.ser.az").exists()
        run(executable, seed, "-d", "--writer=invalid", expected=1)
        run(executable, seed, "-c", "--writer=native", expected=1)
    print("PASS parallel Full verification, stream/native writes, concurrent immediate/deferred deletion and corruption guards")


if __name__ == "__main__":
    main()
