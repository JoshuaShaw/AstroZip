"""Verify hardware CRC compatibility, automatic file concurrency and pool diagnostics."""

import array
import pathlib
import random
import re
import subprocess
import sys
import tempfile


# Execute exact CLI options against generated files only.
def run(executable, path, *options, expected=0):
    result = subprocess.run([executable, str(path), *options], capture_output=True,
                            text=True, encoding="utf-8", input="y\n", timeout=120)
    assert result.returncode == expected, (result.returncode, result.stdout, result.stderr)
    return result.stdout


# Build a valid fixed-size FITS header for generated 16-bit image pixels.
def fits_header(width, height):
    header = b"".join((key.ljust(8) + "= " + value.rjust(20)).ljust(80).encode()
                      for key, value in [("SIMPLE", "T"), ("BITPIX", "16"), ("NAXIS", "2"),
                                         ("NAXIS1", str(width)), ("NAXIS2", str(height))])
    return (header + b"END".ljust(80)).ljust(2880, b" ")


# Cross backend bit identity, actual restoration and scan-driven scheduling.
def main():
    executable = str(pathlib.Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as temporary:
        root = pathlib.Path(temporary)
        path = root / "image.fits"
        rng = random.Random(377)
        pixels = array.array("H", (1000 + rng.randrange(1024) for _ in range(1024 * 1024)))
        if sys.byteorder == "little":
            pixels.byteswap()
        data = pixels.tobytes()
        original = fits_header(1024, 1024) + data + bytes(-len(data) % 2880)
        path.write_bytes(original)
        archive = root / "image.fits.az"
        reference = None
        for backend in ["portable", "auto"]:
            text = run(executable, path, "-c", "--keep", f"--crc={backend}", "--threads=4",
                       "--file-jobs=4", "--profile", "--progress=0")
            assert "PROFILE_CRC backend=" in text and "file jobs: 4" in text
            if backend == "portable":
                assert "PROFILE_CRC backend=portable-crc32c" in text
            stats = re.search(r"PROFILE_POOL workers=(\d+) peak_active=(\d+) completed=(\d+)", text)
            assert stats and 0 < int(stats[2]) <= int(stats[1]) and int(stats[3]) > 0
            cpu = re.search(r"PROFILE_CPU cpu_s=([0-9.e+-]+) wall_s=([0-9.e+-]+) mean_cores=([0-9.e+-]+)", text)
            assert cpu and float(cpu[1]) >= 0 and float(cpu[2]) > 0 and float(cpu[3]) >= 0
            content = archive.read_bytes()
            if reference is None:
                reference = content
            assert content == reference
            archive.unlink()
        archive.write_bytes(reference)
        for backend in ["portable", "auto"]:
            path.unlink()
            text = run(executable, archive, "-d", "--keep", f"--crc={backend}", "--threads=4",
                       "--file-jobs=6", "--writer=native", "--profile", "--progress=0")
            assert path.read_bytes() == original and archive.read_bytes() == reference
            assert "PROFILE_POOL workers=" in text
        run(executable, archive, "-d", "--crc=invalid", expected=1)

        # Sparse, zero-filled payloads exercise metadata scheduling without encoding 256 MiB.
        batch = root / "batch"
        batch.mkdir()
        header = fits_header(4096, 4096)
        size = len(header) + 4096 * 4096 * 2
        size += -size % 2880
        for index in range(8):
            with (batch / f"image_{index}.fits").open("wb") as stream:
                stream.write(header)
                stream.truncate(size)
        text = run(executable, batch, "-c", "--dry-run", "--threads=32", "--memory=2G")
        assert "file jobs: 4 (auto)" in text
        text = run(executable, batch, "-c", "--dry-run", "--threads=32", "--memory=2G", "--file-jobs=6")
        assert "file jobs: 6" in text and "6 (auto)" not in text
        assert len(list(batch.glob("*.fits"))) == 8 and not list(batch.glob("*.az"))
    print("PASS CRC backend bit identity, native restoration, automatic scheduling and pool diagnostics")


if __name__ == "__main__":
    main()
