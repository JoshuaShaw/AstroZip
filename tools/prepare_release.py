"""Verify three-platform artifacts and prepare attachments for a draft release."""
import argparse
import hashlib
from pathlib import Path
import re
import shutil


def prepare(source, output, version, notes):
    if not re.fullmatch(r'\d+\.\d+\.\d+-preview\.\d+', version):
        raise ValueError('This workflow publishes preview versions only')
    stem = f'AstroZip-{version}'
    expected = {stem + suffix for suffix in (
        '-windows-x64.zip', '-macos-arm64.zip', '-linux-x64.tar.gz', '-source.zip')}
    found = {}
    for path in source.rglob('*'):
        if path.is_file() and path.name.endswith(('.zip', '.tar.gz')):
            if path.name in found:
                raise ValueError(f'Duplicate archive: {path.name}')
            found[path.name] = path
    if set(found) != expected:
        raise ValueError(f'Expected {sorted(expected)}, found {sorted(found)}')
    checksums = {}
    for manifest in source.rglob('*SHA256SUMS.txt'):
        for line in manifest.read_text(encoding='utf-8-sig').splitlines():
            if not line.strip():
                continue
            match = re.fullmatch(r'([0-9a-fA-F]{64})\s+\*?([^/\\]+)', line.strip())
            if not match:
                raise ValueError(f'Invalid checksum in {manifest}')
            digest, name = match.groups()
            if name in checksums and checksums[name] != digest.lower():
                raise ValueError(f'Conflicting checksums: {name}')
            checksums[name] = digest.lower()
    if set(checksums) != expected:
        raise ValueError('Checksums must cover exactly the four release archives')
    for name, path in found.items():
        with path.open('rb') as stream:
            digest = hashlib.file_digest(stream, 'sha256').hexdigest()
        if checksums[name] != digest:
            raise ValueError(f'Checksum mismatch: {name}')
    if output.exists():
        raise FileExistsError(f'Refusing to overwrite {output}')
    output.mkdir(parents=True)
    for name, path in found.items():
        shutil.copy2(path, output / name)
    (output / (stem + '-SHA256SUMS.txt')).write_text(''.join(
        f'{checksums[name]}  {name}\n' for name in sorted(expected)), encoding='utf-8')
    shutil.copy2(notes, output / 'release-notes.md')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--input', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--version', required=True)
    parser.add_argument('--notes', type=Path, required=True)
    args = parser.parse_args()
    prepare(args.input, args.output, args.version, args.notes)
