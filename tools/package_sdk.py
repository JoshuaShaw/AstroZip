"""Package only the Qt-free shared C SDK; application release attachments are separate."""
import argparse
import ctypes
import hashlib
import json
from pathlib import Path
import platform
import shutil
import struct
import subprocess
import tarfile
import tempfile
import zipfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=Path('build'))
    parser.add_argument('--triplet', required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    build = args.build.resolve()
    labels = {'x64-windows-static': 'windows-x64', 'x64-linux': 'linux-x64', 'arm64-osx': 'macos-arm64'}
    label = labels[args.triplet]
    expected = {'Windows': 'x64-windows-static', 'Linux': 'x64-linux', 'Darwin': 'arm64-osx'}
    if expected.get(platform.system()) != args.triplet:
        parser.error('SDK triplet must match the native packaging runner')
    architectures = {'x64-windows-static': ('AMD64', 'x86_64'), 'x64-linux': ('x86_64',),
                     'arm64-osx': ('arm64', 'aarch64')}
    if platform.machine() not in architectures[args.triplet]:
        parser.error('SDK architecture does not match the native runner')
    stem = 'AstroZip-SDK-1.0.0-' + label
    output = build / 'sdk_packages'
    output.mkdir(exist_ok=True)
    windows = platform.system() == 'Windows'
    archive_path = output / (stem + ('.zip' if windows else '.tar.gz'))
    if archive_path.exists():
        raise FileExistsError(f'Refusing to overwrite {archive_path}')
    with tempfile.TemporaryDirectory(prefix='astrozip-sdk-package-') as temporary:
        package = Path(temporary) / stem
        subprocess.run(['cmake', '--install', str(build), '--prefix', str(package),
                        '--config', 'Release', '--component', 'AstroZipSDK'], check=True)
        shutil.copy2(root / 'sdk/README.md', package / 'README.md')
        notices = package / 'share/astrozip-sdk/licenses/dependencies'
        notices.mkdir(parents=True, exist_ok=True)
        for port in ['blake3', 'cfitsio', 'expat', 'zlib', 'zstd']:
            shutil.copy2(build / 'vcpkg_installed' / args.triplet / 'share' / port / 'copyright',
                         notices / (port + '.txt'))
        commit = subprocess.run(['git', 'rev-parse', 'HEAD'], cwd=root, text=True,
                                capture_output=True, check=True).stdout.strip()
        (package / 'BUILD-INFO.json').write_text(json.dumps({
            'sdk_version': '1.0.0', 'abi': 1, 'engine': '1.4.0-dev', 'archive': 'AZ 1.2',
            'triplet': args.triplet, 'commit': commit, 'build_os': platform.platform(),
            'linkage': 'shared C ABI; no Qt dependency'}, indent=2) + '\n')
        if platform.system() == 'Darwin':
            for library in (package / 'lib').glob('*.dylib'):
                if not library.is_symlink():
                    subprocess.run(['codesign', '--force', '--sign', '-', str(library)], check=True)
        if windows:
            with zipfile.ZipFile(archive_path, 'w', zipfile.ZIP_DEFLATED) as archive:
                for file in sorted(package.rglob('*')):
                    if file.is_file():
                        archive.write(file, str(Path(stem) / file.relative_to(package)))
        else:
            with tarfile.open(archive_path, 'w:gz') as archive:
                archive.add(package, arcname=stem)
        relocated = Path(temporary) / 'relocated'
        if windows:
            with zipfile.ZipFile(archive_path) as archive:
                archive.extractall(relocated)
            libraries = list((relocated / stem / 'bin').glob('astrozip_codec.dll'))
        else:
            with tarfile.open(archive_path) as archive:
                archive.extractall(relocated, filter='data')
            libraries = [p for p in (relocated / stem / 'lib').rglob('*')
                         if p.is_file() and not p.is_symlink() and p.name.startswith('libastrozip_codec')]
        if len(libraries) != 1:
            raise RuntimeError(f'Expected one shared SDK library: {libraries}')
        # Use a fresh subprocess, allowing the Windows temporary directory to be removed.
        check = '''import ctypes as c, pathlib, struct, sys
lib = c.CDLL(sys.argv[1])
lib.astrozip_sdk_abi_version.restype = c.c_uint32
assert lib.astrozip_sdk_abi_version() == 1
root = pathlib.Path(sys.argv[2]); raw = bytearray(178 + 4096)
raw[:14] = b'LUCAM-RECORDER'; struct.pack_into('<7I', raw, 14, 0,0,0,64,64,8,1)
source, archive, restored = [root / name for name in ['input.ser','archive.az','restored.ser']]
source.write_bytes(raw)
error = c.create_string_buffer(1024)
for name, left, right in [('compress',source,archive),('decompress',archive,restored)]:
 f = getattr(lib, 'astrozip_' + name + '_file')
 f.argtypes = [c.c_char_p,c.c_char_p,c.c_void_p,c.c_void_p,c.c_size_t]; f.restype = c.c_int
 result = f(str(left).encode('utf-8'),str(right).encode('utf-8'),None,error,len(error))
 assert result == 0, (result,error.value)
assert source.read_bytes() == restored.read_bytes() == raw
'''
        import sys
        subprocess.run([sys.executable, '-c', check, str(libraries[0]), str(relocated)], check=True)
    with archive_path.open('rb') as stream:
        digest = hashlib.file_digest(stream, 'sha256').hexdigest()
    (output / (stem + '-SHA256SUMS.txt')).write_text(f'{digest}  {archive_path.name}\n')
    print(f'Created and relocation-tested SDK: {archive_path}')


if __name__ == '__main__':
    main()
