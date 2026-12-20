"""Additional integrity, interrupted archive and no-overwrite checks."""

import sys, tempfile, struct, subprocess, os, random
from pathlib import Path


from legacy_options import retaining_options


# Run this isolated test suite and report failures.
def main():
    exe = Path(sys.argv[1]).resolve()


    # Compute the fixture metadata CRC32C.
    def crc(b):
        v = 4294967295
        for x in b:
            v ^= x
            for _ in range(8):
                v = v >> 1 ^ (2197175160 if v & 1 else 0)
        return v ^ 4294967295


    # Run the CLI and validate its exit status.
    def run(*args, rc=0, reply=""):
        r = subprocess.run(
            [exe, *map(str, retaining_options(args))],
            text=True,
            input=reply,
            capture_output=True,
            timeout=60,
        )
        assert r.returncode == rc, (args, r.stdout, r.stderr)
        return r.stdout

    with tempfile.TemporaryDirectory() as d:
        p = Path(d) / "check.ser"
        raw = (b"LUCAM-RECORDER" + struct.pack("<7I", 0, 0, 0, 1024, 1024, 8, 1)).ljust(
            178, b"\x00"
        ) + random.Random(42).randbytes(1048576)
        p.write_bytes(raw)
        run(p, "-c")
        a = Path(str(p) + ".az")
        orig = a.read_bytes()
        bad = bytearray(orig)
        bad[-156] = 0
        struct.pack_into("<I", bad, len(bad) - 12, 0)
        struct.pack_into("<I", bad, len(bad) - 12, crc(bad[-160:]))
        a.write_bytes(bad)
        assert "upgraded to Full" in run(a, "--verify", rc=6)
        a.write_bytes(orig)
        changed = bytearray(raw)
        changed[4096] ^= 1
        p.write_bytes(changed)
        run(a, "--verify", "--check=quick")
        run(a, "--verify", "--check=normal", rc=6)
        run(d, "--clean=original", rc=6)
        assert p.read_bytes() == changed
        p.write_bytes(raw)
        run(d, "--clean=compressed", "--dry-run")
        assert a.read_bytes() == orig
        if os.name == "posix":
            import fcntl

            with p.open("rb") as f:
                fcntl.flock(f, fcntl.LOCK_EX)
                run(d, "--clean=original", reply="y\n", rc=5)
                assert p.exists()
        run(d, "--clean=original", "--check=quick", reply="n\n", rc=2)
        assert p.exists()
        run(d, "--clean=original", "--check=quick", reply="y\n")
        assert not p.exists()
        a.write_bytes(orig[:-3])
        run(a, "-d", rc=6)
        assert not p.exists()
    print(
        "PASS forced Full, sample limitations, corruption, deletion guards and dry run"
    )
    with tempfile.TemporaryDirectory() as d:
        p = Path(d) / "pixel.ser"
        rng = random.Random(51)
        pixels = bytes((15 + rng.randrange(4) for _ in range(262144)))
        original = (
            b"LUCAM-RECORDER" + struct.pack("<7I", 0, 0, 0, 512, 512, 8, 1)
        ).ljust(178, b"\x00") + pixels
        p.write_bytes(original)
        run(p, "-c")
        a = Path(str(p) + ".az")
        good = a.read_bytes()
        assert struct.unpack_from("<HH", good, 8) == (1, 2)
        assert struct.unpack_from("<Q", good, 32)[0] == 3
        h = struct.unpack_from("<I", good, 12)[0]
        pos = h + 44 + struct.unpack_from("<Q", good, h + 8)[0]
        assert good[pos + 16 : pos + 20] == bytes([4, 0, 1, 1])
        p.unlink()
        bad = bytearray(good)
        bad[pos + 44] ^= 1
        a.write_bytes(bad)
        run(a, "-d", "--delete", rc=6)
        assert not p.exists() and a.exists()
        a.write_bytes(good)
        run(a, "-d")
        assert p.read_bytes() == original
    print("PASS rANS selection, corrupt archive retention and complete restoration")


if __name__ == "__main__":
    main()
