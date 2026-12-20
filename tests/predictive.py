"""Predictor selection and full restoration using a synthetic image."""

import pathlib, sys, tempfile, subprocess, struct, random


# Run this isolated test suite and report failures.
def main():
    exe = str(pathlib.Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as folder:
        p = pathlib.Path(folder) / "image.fits"


        # Run this isolated test suite and report failures.
        def card(k, v):
            return (k.ljust(8) + "= " + v.rjust(20)).ljust(80).encode()

        h = b"".join(
            (
                card(k, v)
                for k, v in [
                    ("SIMPLE", "T"),
                    ("BITPIX", "16"),
                    ("NAXIS", "2"),
                    ("NAXIS1", "512"),
                    ("NAXIS2", "512"),
                ]
            )
        ) + b"END".ljust(80)
        h = h.ljust((len(h) + 2879) // 2880 * 2880, b" ")
        rng = random.Random(77)
        data = b"".join(
            (
                struct.pack(">H", (x + y + 100 + rng.randrange(16)) * 16 & 65535)
                for y in range(512)
                for x in range(512)
            )
        )
        orig = h + data + b"\x00" * (-len(data) % 2880)
        p.write_bytes(orig)
        subprocess.run(
            [exe, str(p), "-c", "--keep", "--threads=2"], check=True, capture_output=True
        )
        a = pathlib.Path(str(p) + ".az")
        b = a.read_bytes()
        pos = struct.unpack_from("<I", b, 12)[0]
        found = False
        while b[pos : pos + 8] != b"AZINDEX1":
            n = struct.unpack_from("<Q", b, pos + 8)[0]
            found |= struct.unpack_from("<H", b, pos + 16)[0] == 5
            pos += 44 + n
        assert found
        p.unlink()
        subprocess.run([exe, str(a), "-d", "--keep"], check=True, capture_output=True)
        assert p.read_bytes() == orig
        print("PASS predictive selection and complete FITS restoration")


if __name__ == "__main__":
    main()
