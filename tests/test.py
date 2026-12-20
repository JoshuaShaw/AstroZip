"""Integration tests. Only create/delete generated data in temporary directories."""

import sys, struct, tempfile, subprocess, os, hashlib, random, zlib, shutil
from pathlib import Path


from legacy_options import retaining_options


# Run this isolated test suite and report failures.
def main():
    exe = Path(sys.argv[1]).resolve()
    count = 0


    # Run the CLI and validate its exit status.
    def run(*args, reply="", rc=0):
        nonlocal count
        result = subprocess.run(
            [exe, *map(str, retaining_options(args))],
            input=reply,
            text=True,
            capture_output=True,
            timeout=90,
        )
        assert result.returncode == rc, (
            args,
            result.returncode,
            result.stdout,
            result.stderr,
        )
        count += 1
        return result.stdout


    # Build a synthetic FITS fixture.
    def fits(depth=16):
        w = abs(depth) // 8
        hdr = (
            "".join(
                (
                    s.ljust(80)
                    for s in (
                        "SIMPLE  =                    T",
                        "BITPIX  = " + str(depth),
                        "NAXIS   = 2",
                        "NAXIS1  = 512",
                        "NAXIS2  = 512",
                        "END",
                    )
                )
            )
            .ljust(2880)
            .encode()
        )
        data = b"".join(((100 + i % 9).to_bytes(w, "big") for i in range(512 * 512)))
        return hdr + data + b"\x00" * (-len(data) % 2880)


    # Build a synthetic SER fixture.
    def ser():
        h = b"LUCAM-RECORDER" + struct.pack("<7I", 0, 0, 0, 512, 512, 16, 18)
        rng = random.Random(11)
        return (
            h.ljust(178, b"\x00")
            + b"".join(
                (
                    struct.pack("<H", rng.randint(100, 140) * 16)
                    for i in range(512 * 512)
                )
            )
            * 18
            + bytes(144)
        )


    # Build a padded RIFF chunk.
    def chunk(key, data):
        return key + struct.pack("<I", len(data)) + data + bytes(len(data) % 2)


    # Build a supported AVI fixture.
    def avi(compressed=False):
        tag = b"MJPG" if compressed else b"Y800"
        stream = chunk(b"strh", (b"vids" + tag).ljust(56, b"\x00")) + chunk(
            b"strf", struct.pack("<IIIHH4s", 40, 128, 128, 1, 8, tag).ljust(40, b"\x00")
        )
        return chunk(
            b"RIFF",
            b"AVI "
            + chunk(b"LIST", b"hdrl" + chunk(b"LIST", b"strl" + stream))
            + chunk(
                b"LIST",
                b"movi" + chunk(b"00dc" if compressed else b"00db", bytes(16384)),
            ),
        )


    # Build an XISF fixture.
    def xisf():
        x = b'<xisf><Image geometry="64:64:1" sampleFormat="UInt16" location="attachment:512:8192"/></xisf>'
        return (b"XISF0100" + struct.pack("<II", len(x), 0) + x).ljust(
            512, b" "
        ) + bytes(8192)


    # Build a TIFF fixture.
    def tiff():
        tags = [
            (256, 128),
            (257, 128),
            (258, 16),
            (259, 1),
            (273, 128),
            (278, 128),
            (279, 32768),
        ]
        return (
            b"II"
            + struct.pack("<HIH", 42, 8, len(tags))
            + b"".join((struct.pack("<HHII", t, 4, 1, v) for t, v in tags))
            + bytes(4)
        ).ljust(128, b"\x00") + bytes(32768)

    with tempfile.TemporaryDirectory() as d:
        root = Path(d)
        sub = root / "Ciel étoilé 天文"
        sub.mkdir()
        data = {
            "star.FITS": fits(),
            "float.fts": fits(-32),
            "eight.fit": fits(8),
            "wide.fit": fits(32),
            "a.ser": ser(),
            "vid.avi": avi(),
            "store.avi": avi(True),
            "raw.xisf": xisf(),
            "test.tiff": tiff(),
        }
        for file, content in data.items():
            (sub / file).write_bytes(content)
        run(root, "-c", "--dry-run")
        assert not list(sub.glob("*.az"))
        print(run(root, "-c", "--threads=4", "--memory=512M"))
        for mode in ("quick", "normal", "full"):
            run(root, "--verify", "--check=" + mode)
        for file, content in data.items():
            az = sub / (file + ".az")
            b = az.read_bytes()
            assert b[:8] == b"ASTROZIP" and b[-8:] == b"AZIPEND!" and (b[-156] == 1)
            if file == "store.avi":
                h = struct.unpack_from("<I", b, 12)[0]
                assert b[h + 16] == 0 and b[h + 44 : h + 44 + len(content)] == content
        print(
            "Bytes raw, zip/deflate payload only, az:",
            sum(map(len, data.values())),
            sum((len(zlib.compress(v)) for v in data.values())),
            sum((f.stat().st_size for f in sub.glob("*.az"))),
        )
        run(root, "-c", rc=2)
        run(root, "-c", "--delete", "--check=quick", reply="y\nn\n", rc=2)
        assert (sub / "a.ser").is_file()
        run(root, "--clean=original", reply="y\n")
        run(root, "--verify", "--check=full")
        run(root, "-d", "--delete=deferred")
        assert not list(sub.glob("*.az"))
        for file, content in data.items():
            assert (sub / file).read_bytes() == content
        p = sub / "star.FITS"
        az = sub / "star.FITS.az"
        run(p, "-c", "--delete=immediate")
        assert not p.exists()
        renamed = sub / "other.ser.az"
        az.rename(renamed)
        assert "WARNING" in run(renamed, "-d", "--delete")
        renamed = renamed.with_suffix("")
        assert renamed.read_bytes() == data[p.name]
        renamed.rename(p)
        run(p, "-c")
        old = az.read_bytes()
        p.write_bytes(fits(8))
        run(root, "-c", reply="y\n", rc=6)
        assert not (sub / "a.ser.az").exists()
        p.write_bytes(data[p.name])
        for offset in (0, 60, len(old) // 2, len(old) - 1):
            bad = bytearray(old)
            bad[offset] ^= 1
            az.write_bytes(bad)
            run(az, "--verify", "--check=full", rc=3 if offset == 0 else 6)
            assert p.exists()
        az.write_bytes(old)
        run(root, "--clean=compressed", reply="y\n")
        assert not az.exists()
        bad = sub / "trunc.ser"
        bad.write_bytes(ser()[:300])
        run(root, "-c", rc=3)
        assert not list(sub.glob("*.az"))
        bad.unlink()
        p.chmod(292)
        run(p, "-c", "--delete", rc=5)
        assert p.exists()
        p.chmod(384)
        run(az, "-d", "--delete=immediate", reply="y\n")
        assert not az.exists()
        run(p, "-c", "--threads=1", "--memory=64M", "--log=" + str(root / "run.log"))
        run(root, "--verify", "--dry-run", "--log=test", rc=1)
        assert not list(sub.glob("*.tmp"))
    print("PASS", count, "CLI invocations")


if __name__ == "__main__":
    main()
