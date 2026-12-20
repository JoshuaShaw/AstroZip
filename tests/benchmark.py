"""Deterministic synthetic CCD-like data. Standard ZIP. Optional installed RAR CLI."""

from legacy_options import retaining_options
import sys, tempfile, subprocess, random, shutil, struct, zipfile, time, array
from pathlib import Path


# Run this isolated test suite and report failures.
def main():
    exe = Path(sys.argv[1]).resolve()
    rng = random.Random(13980)


    # Generate one benchmark fixture.
    def make(depth, d):
        n = 1024 * 1024
        if depth == 8:
            raw = bytes((rng.randrange(12, 44) for _ in range(n)))
            header = (
                b"LUCAM-RECORDER" + struct.pack("<7I", 0, 0, 0, 512, 512, 8, 4)
            ).ljust(178, b"\x00")
            return ("raw8.ser", header + raw)
        samples = array.array(
            "H", (rng.randrange(300, 364) << 16 - depth for _ in range(n))
        )
        if sys.byteorder == "little":
            samples.byteswap()
        header = (
            "".join(
                (
                    s.ljust(80)
                    for s in (
                        "SIMPLE  =                    T",
                        "BITPIX  = 16",
                        "NAXIS   = 2",
                        "NAXIS1  = 1024",
                        "NAXIS2  = 1024",
                        "END",
                    )
                )
            )
            .ljust(2880)
            .encode()
        )
        return ("raw%d.fits" % depth, header + samples.tobytes() + bytes(-2 * n % 2880))

    with tempfile.TemporaryDirectory() as tmp:
        d = Path(tmp)
        print("sample,raw,zip6,zip9,az,rar5_default,rar5_best")
        for depth in [8, 12, 16]:
            name, data = make(depth, d)
            p = d / name
            p.write_bytes(data)
            lengths = []
            for level in [6, 9]:
                with zipfile.ZipFile(
                    d / "test.zip",
                    "w",
                    compression=zipfile.ZIP_DEFLATED,
                    compresslevel=level,
                ) as z:
                    z.write(p, name)
                lengths.append((d / "test.zip").stat().st_size)


            # Run the CLI and validate its exit status.
            def run(*args):
                subprocess.run([exe, *retaining_options(args)], check=True, stdout=subprocess.DEVNULL)

            run(p, "-c")
            az = Path(str(p) + ".az")
            lengths.append(az.stat().st_size)
            for level in ("-m3", "-m5"):
                if not shutil.which("rar"):
                    lengths.append("not-tested")
                    continue
                archive = d / "test.rar"
                subprocess.run(
                    ["rar", "a", "-idq", "-ma5", level, "-ep", archive, p], check=True
                )
                lengths.append(archive.stat().st_size)
                archive.unlink()
            p.unlink()
            run(az, "-d")
            assert p.read_bytes() == data
            print(name, len(data), *lengths, sep=",")


if __name__ == "__main__":
    main()
