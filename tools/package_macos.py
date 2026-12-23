"""Deploy a tested Qt Widgets bundle, its real CLI, notices and matching Qt base source."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import tarfile
import tempfile


def run(*args, **kwargs):
    return subprocess.run([str(a) for a in args], check=True, text=True,
                          capture_output=True, **kwargs).stdout.strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=Path("build"))
    parser.add_argument("--version", required=True)
    parser.add_argument("--qt-prefix", type=Path, required=True)
    parser.add_argument("--qt-source", type=Path, required=True, help="Matching unmodified qtbase source directory")
    parser.add_argument("--triplet", default="arm64-osx")
    args = parser.parse_args()
    if platform.system() != "Darwin":
        parser.error("Run on the macOS build runner.")
    if not re.fullmatch(r"\d+\.\d+\.\d+(?:-(?:preview|beta|rc)\.\d+)?", args.version):
        parser.error("Use a numeric release version, optionally followed by -preview.N, -beta.N or -rc.N")
    root = Path(__file__).resolve().parents[1]
    build = args.build.resolve()
    qt = args.qt_prefix.resolve()
    source = args.qt_source.resolve()
    qt_version = run(qt / "bin/qmake", "-query", "QT_VERSION")
    config = (source / ".cmake.conf").read_text()
    if f'"{qt_version}"' not in config or not (source / "LICENSES/LGPL-3.0-only.txt").exists():
        raise RuntimeError("Qt source version or LGPL license does not match the installed Qt runtime")
    output = build / "desktop_packages"
    output.mkdir(exist_ok=True)
    arch = "arm64" if args.triplet == "arm64-osx" else "x64"
    stem = f"AstroZip-{args.version}-macos-{arch}"
    zip_path = output / (stem + ".zip")
    if zip_path.exists():
        raise FileExistsError(f"Refusing to overwrite {zip_path}")
    with tempfile.TemporaryDirectory(prefix="astrozip-macos-") as temporary:
        package = Path(temporary) / stem
        package.mkdir()
        run("cmake", "--install", build, "--prefix", package, "--config", "Release")
        app = package / "AstroZip.app"
        executable = app / "Contents/MacOS/AstroZip"
        cli = app / "Contents/MacOS/astrozip-cli"
        if executable.name.casefold() == cli.name.casefold():
            raise RuntimeError("GUI and bundled CLI names collide on case-insensitive filesystems")
        shutil.copy2(package / "bin/astrozip", cli)
        binaries = [path.name.casefold() for path in (app / "Contents/MacOS").iterdir()]
        if len(binaries) != len(set(binaries)):
            raise RuntimeError("Bundle contains case-colliding executables; rebuild in a clean directory")
        shutil.rmtree(package / "bin")
        if not run(cli, "--version").startswith("AstroZip " + args.version.split("-")[0]):
            raise RuntimeError("Executable version does not match the release label")
        expected_arch = "arm64" if arch == "arm64" else "x86_64"
        if expected_arch not in run("lipo", "-archs", cli).split():
            raise RuntimeError("CLI architecture does not match the package name")
        iconset = Path(temporary) / "AstroZip.iconset"
        iconset.mkdir()
        for size in (16, 32, 128, 256, 512):
            for scale in (1, 2):
                name = f"icon_{size}x{size}" + ("@2x" if scale == 2 else "") + ".png"
                run("sips", "-z", size * scale, size * scale, root / "assets/astrozip.png",
                    "--out", iconset / name)
        resources = app / "Contents/Resources"
        resources.mkdir(exist_ok=True)
        run("iconutil", "-c", "icns", iconset, "-o", resources / "AstroZip.icns")
        run(qt / "bin/macdeployqt", app, f"-executable={cli}", "-always-overwrite", "-verbose=1")
        if not (app / "Contents/PlugIns/platforms/libqcocoa.dylib").exists():
            raise RuntimeError("The macOS Cocoa platform plugin was not deployed")
        # macdeployqt may only select Cocoa; package offscreen explicitly for relocation tests.
        offscreen = qt / "plugins/platforms/libqoffscreen.dylib"
        if not offscreen.exists():
            raise RuntimeError("The Qt SDK has no offscreen platform plugin")
        shutil.copy2(offscreen, app / "Contents/PlugIns/platforms/libqoffscreen.dylib")
        run(qt / "bin/macdeployqt", app, f"-executable={cli}",
            f"-executable={app / 'Contents/PlugIns/platforms/libqoffscreen.dylib'}",
            "-always-overwrite", "-verbose=1")
        notices = package / "licenses/dependencies"
        notices.mkdir(parents=True, exist_ok=True)
        for port in ("blake3", "cfitsio", "expat", "zlib", "zstd"):
            shutil.copy2(build / "vcpkg_installed" / args.triplet / "share" / port / "copyright",
                         notices / (port + ".txt"))
        shutil.copytree(source / "LICENSES", notices / "Qt-LICENSES")
        # Source travels with the download so recipients do not depend on an upstream-only offer.
        with tarfile.open(package / f"qtbase-{qt_version}-source.tar.gz", "w:gz") as archive:
            archive.add(source, arcname=f"qtbase-{qt_version}")
        (package / "Qt-NOTICE.txt").write_text(
            f"This application dynamically links Qt {qt_version} Core, Gui and Widgets under LGPLv3.\n"
            "Copyright (C) The Qt Company Ltd. and other Qt contributors.\n"
            "License texts: licenses/dependencies/Qt-LICENSES. Matching unmodified Qt base source,\n"
            "including third-party notices, is included in qtbase-" + qt_version + "-source.tar.gz.\n"
            "You may replace the Qt frameworks/plugins or rebuild AstroZip with modified Qt.\n"
            "Rebuilding and ad-hoc signing instructions are in README-Desktop.md.\n", encoding="utf-8")
        dependencies = {}
        macho = {b"\xcf\xfa\xed\xfe", b"\xce\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca", b"\xca\xfe\xba\xbf"}
        for file in app.rglob("*"):
            if not file.is_file() or file.is_symlink():
                continue
            with file.open("rb") as stream:
                if stream.read(4) not in macho:
                    continue
            linked = run("otool", "-L", file)
            dependencies[str(file.relative_to(app))] = linked.replace(str(package), "<package>")
            for line in linked.splitlines()[1:]:
                if not line.startswith(("\t", " ")):
                    continue  # Universal binaries contain another non-indented architecture header.
                dependency = line.strip().split(" (", 1)[0]
                if not dependency.startswith(("/System/Library/", "/usr/lib/", "@")):
                    raise RuntimeError(f"Unbundled non-system dependency: {file.name}: {dependency}")
            # A developer-machine RPATH can mask a missing framework during the smoke test.
            load_commands = run("otool", "-l", file)
            for rpath in set(re.findall(r"cmd LC_RPATH\n.*?\n\s*path (.*?) \(offset", load_commands)):
                if rpath.startswith("/") and not rpath.startswith(("/usr/lib/", "/System/Library/")):
                    run("install_name_tool", "-delete_rpath", rpath, file)
        (package / "DEPENDENCIES.json").write_text(json.dumps(dependencies, indent=2) + "\n")
        # Ad-hoc integrity signing is not Developer ID signing or Apple notarization.
        run("codesign", "--force", "--deep", "--sign", "-", app)
        run("codesign", "--verify", "--deep", "--strict", app)
        metadata = {"release": args.version, "qt": qt_version, "architecture": arch,
                    "git_commit": run("git", "rev-parse", "HEAD", cwd=root),
                    "signing": "ad-hoc; not Developer ID signed or notarized"}
        (package / "BUILD-INFO.json").write_text(json.dumps(metadata, indent=2) + "\n")
        run("ditto", "-c", "-k", "--sequesterRsrc", "--keepParent", package, zip_path)
        # Validate the actual archive after extraction to a different path.
        relocated = Path(temporary) / "relocated"
        run("ditto", "-x", "-k", zip_path, relocated)
        relocated_app = relocated / stem / "AstroZip.app"
        environment = os.environ.copy()
        for name in list(environment):
            if name.startswith(("QT_", "QML", "DYLD_")):
                environment.pop(name)
        environment["QT_QPA_PLATFORM"] = "offscreen"
        run(relocated_app / "Contents/MacOS/AstroZip", "--self-test", env=environment, timeout=30)
        run(relocated_app / "Contents/MacOS/astrozip-cli", "--version", env=environment, timeout=15)
    digest = hashlib.sha256(zip_path.read_bytes()).hexdigest()
    (output / (stem + "-SHA256SUMS.txt")).write_text(f"{digest}  {zip_path.name}\n")
    print(f"Created and relocation-tested: {zip_path}")


if __name__ == "__main__":
    main()
