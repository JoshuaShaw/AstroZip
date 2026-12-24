"""Package Linux GUI/CLI with system Qt dependencies; preserve executable modes."""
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
    result = subprocess.run([str(a) for a in args], text=True, capture_output=True, **kwargs)
    if result.returncode:
        raise RuntimeError(f"{args[0]} failed ({result.returncode}):\n{result.stdout}\n{result.stderr}")
    return result.stdout.strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=Path('build'))
    parser.add_argument('--version', required=True)
    args = parser.parse_args()
    if platform.system() != 'Linux' or platform.machine() not in ('x86_64', 'AMD64'):
        parser.error('This package recipe targets Linux x86_64.')
    if not re.fullmatch(r'\d+\.\d+\.\d+(?:-(?:preview|beta|rc)\.\d+)?', args.version):
        parser.error('Invalid release version')
    root = Path(__file__).resolve().parents[1]
    build = args.build.resolve()
    output = build / 'desktop_packages'
    output.mkdir(exist_ok=True)
    stem = f'AstroZip-{args.version}-linux-x64'
    archive_path = output / (stem + '.tar.gz')
    if archive_path.exists():
        raise FileExistsError(f'Refusing to overwrite {archive_path}')
    environment = os.environ.copy()
    for key in list(environment):
        if key.startswith(('QT_', 'QML', 'LD_')):
            environment.pop(key)
    environment['QT_QPA_PLATFORM'] = 'offscreen'
    with tempfile.TemporaryDirectory(prefix='astrozip-linux-') as temporary:
        package = Path(temporary) / stem
        run('cmake', '--install', build, '--prefix', package, '--config', 'Release')
        dependencies = {}
        for name in ('astrozip', 'astrozip_gui'):
            executable = package / 'bin' / name
            if not os.access(executable, os.X_OK):
                raise RuntimeError(f'Missing executable: {executable}')
            linked = run('ldd', executable, env=environment)
            if 'not found' in linked:
                raise RuntimeError(f'Missing runtime dependencies:\n{linked}')
            # vcpkg libraries must be statically linked; only system shared libraries remain.
            for dependency in re.findall(r'=> (/\S+)', linked):
                if not dependency.startswith(('/lib/', '/lib64/', '/usr/lib/', '/usr/lib64/')):
                    raise RuntimeError(f'Non-system runtime dependency: {dependency}')
            dependencies[name] = linked
        notices = package / 'licenses/dependencies'
        notices.mkdir(parents=True, exist_ok=True)
        for port in ('blake3', 'cfitsio', 'expat', 'zlib', 'zstd'):
            shutil.copy2(build / 'vcpkg_installed/x64-linux/share' / port / 'copyright',
                         notices / (port + '.txt'))
        shutil.copy2(root / 'README-Linux.md', package)
        shutil.copy2(root / 'docs/Download.zh-CN.md', package / 'Download.zh-CN.md')
        (package / 'DEPENDENCIES.json').write_text(json.dumps(dependencies, indent=2) + '\n')
        commit = run('git', 'rev-parse', 'HEAD', cwd=root)
        metadata = {'release': args.version, 'architecture': 'x86_64', 'git_commit': commit,
                    'os_release': Path('/etc/os-release').read_text(),
                    'runtime': 'system Qt 6; not a universal or self-contained Linux bundle'}
        (package / 'BUILD-INFO.json').write_text(json.dumps(metadata, indent=2) + '\n')
        with tarfile.open(archive_path, 'w:gz') as archive:
            archive.add(package, arcname=stem)
        relocated = Path(temporary) / 'relocated'
        with tarfile.open(archive_path) as archive:
            archive.extractall(relocated, filter='data')
        executable_dir = relocated / stem / 'bin'
        version = run(executable_dir / 'astrozip', '--version', env=environment, timeout=15)
        if f'AstroZip {args.version.split("-")[0]}' not in version:
            raise RuntimeError(f'Release version does not match executable: {version}')
        run(executable_dir / 'astrozip_gui', '--self-test', env=environment, timeout=30)
    with archive_path.open('rb') as stream:
        digest = hashlib.file_digest(stream, 'sha256').hexdigest()
    (output / (stem + '-SHA256SUMS.txt')).write_text(f'{digest}  {archive_path.name}\n')
    print(f'Created and relocation-tested: {archive_path}')


if __name__ == '__main__':
    main()
