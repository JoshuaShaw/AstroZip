"""Exercise the real C ABI, C example, legacy CLI interoperability and safe failures."""
import concurrent.futures
import ctypes as c
from pathlib import Path
import signal
import struct
import subprocess
import sys
import tempfile

library, cli, example = map(str, sys.argv[1:])
sdk = c.CDLL(library)
class Options(c.Structure):
    _fields_ = [('struct_size', c.c_uint32), ('threads', c.c_uint32),
                ('memory_budget_bytes', c.c_uint64), ('reserved', c.c_uint32 * 4)]
class Info(c.Structure):
    _fields_ = [('struct_size', c.c_uint32), ('archive_major', c.c_uint32),
                ('archive_minor', c.c_uint32), ('file_family', c.c_uint32),
                ('original_size', c.c_uint64), ('archive_size', c.c_uint64),
                ('full_verified_flag', c.c_uint32), ('reserved', c.c_uint32)]
sdk.astrozip_sdk_abi_version.restype = c.c_uint32
sdk.astrozip_options_init.argtypes = [c.POINTER(Options)]
for name in ['compress', 'decompress', 'verify']:
    function = getattr(sdk, 'astrozip_' + name + '_file')
    function.argtypes = [c.c_char_p, c.c_char_p, c.POINTER(Options), c.c_void_p, c.c_size_t]
    function.restype = c.c_int
sdk.astrozip_get_archive_info.argtypes = [c.c_char_p, c.POINTER(Info), c.c_void_p, c.c_size_t]
sdk.astrozip_get_archive_info.restype = c.c_int

def encoded(path):
    return str(path).encode('utf-8') if path is not None else None

def call(name, source, target=None, options=None, expected=0):
    error = c.create_string_buffer(1024)
    status = getattr(sdk, 'astrozip_' + name + '_file')(
        encoded(source), encoded(target), c.byref(options) if options else None, error, len(error))
    assert status == expected, (name, status, error.value)
    if status:
        assert error.value
    else:
        assert error.value == b''

original_handler = signal.getsignal(signal.SIGINT)
assert sdk.astrozip_sdk_abi_version() == 1
with tempfile.TemporaryDirectory(prefix='astrozip-sdk-') as directory:
    root = Path(directory) / '中文 & café'
    root.mkdir()
    source = root / 'capture.ser'
    data = bytearray(178 + 64 * 64 * 2)
    data[:14] = b'LUCAM-RECORDER'
    struct.pack_into('<7I', data, 14, 0, 0, 0, 64, 64, 8, 2)
    for i in range(178, len(data)):
        data[i] = (i * 19 + i // 64) & 255
    source.write_bytes(data)
    options = Options()
    sdk.astrozip_options_init(c.byref(options))
    assert options.struct_size == c.sizeof(Options)
    options.threads = 2
    archive = root / 'anything.az'
    restored = root / 'restored.ser'
    call('compress', source, archive, options)
    assert source.read_bytes() == data
    call('verify', archive, source)
    call('decompress', archive, restored)
    assert restored.read_bytes() == data and archive.exists()
    error = c.create_string_buffer(1024)
    info = Info(struct_size=c.sizeof(Info))
    assert sdk.astrozip_get_archive_info(encoded(archive), c.byref(info), error, len(error)) == 0
    assert info.original_size == len(data) and info.archive_size == archive.stat().st_size
    assert info.archive_major == 1 and info.file_family == 2 and info.full_verified_flag == 1
    # FITS integer and floating-point files, including exact NaN payload bits.
    for depth in (16, -32):
        cards = ['SIMPLE  =                    T', 'BITPIX  = ' + str(depth), 'NAXIS   = 2',
                 'NAXIS1  = 8', 'NAXIS2  = 8', 'END']
        header = ''.join(card.ljust(80) for card in cards).ljust(2880).encode('ascii')
        payload = b''.join((value.to_bytes(2, 'big') if depth == 16 else
                            struct.pack('>I', 0x7fc00000 + value)) for value in range(64))
        fits_bytes = header + payload + bytes(-len(payload) % 2880)
        fits_source = root / f'image-{depth}.fits'
        fits_source.write_bytes(fits_bytes)
        fits_archive, fits_restored = root / f'image-{depth}.az', root / f'image-{depth}-restored.fits'
        call('compress', fits_source, fits_archive)
        call('decompress', fits_archive, fits_restored)
        assert fits_restored.read_bytes() == fits_source.read_bytes() == fits_bytes
    # Never overwrite the input, an existing output, or a different existing archive.
    before = archive.read_bytes()
    call('compress', source, source, expected=3)
    call('compress', source, archive, expected=3)
    call('decompress', archive, restored, expected=3)
    assert archive.read_bytes() == before and source.read_bytes() == data
    call('compress', root / 'missing.ser', root / 'missing.az', expected=2)
    unsupported = root / 'plain.txt'
    unsupported.write_text('text')
    call('compress', unsupported, root / 'unsupported.az', expected=4)
    options.struct_size = 0
    call('compress', source, root / 'bad-options.az', options, expected=1)
    sdk.astrozip_options_init(c.byref(options))
    options.reserved[0] = 1
    call('verify', archive, options=options, expected=1)
    tiny = c.create_string_buffer(b'xx', 3)
    assert sdk.astrozip_compress_file(None, encoded(archive), None, tiny, 1) == 1
    assert tiny.raw == b'\0x\0'
    assert sdk.astrozip_verify_file(b'\xff', None, None, error, len(error)) == 1
    assert sdk.astrozip_verify_file(encoded(archive), None, None, None, 10) == 1
    assert sdk.astrozip_verify_file(encoded(archive), None, None, None, 0) == 0
    corrupted = root / 'corrupt.az'
    bad = bytearray(before)
    header_size = struct.unpack_from('<I', bad, 12)[0]
    bad[header_size + 44] ^= 1
    corrupted.write_bytes(bad)
    call('verify', corrupted, expected=6)
    call('decompress', corrupted, root / 'bad.ser', expected=6)
    assert not (root / 'bad.ser').exists()
    mismatch = root / 'mismatch.ser'
    altered = bytearray(data)
    altered[-1] ^= 1
    mismatch.write_bytes(altered)
    call('verify', archive, mismatch, expected=6)
    # Existing CLI reads SDK-produced AZ; SDK reads the CLI's untouched format.
    cli_dir = root / 'cli'
    cli_dir.mkdir()
    cli_archive = cli_dir / 'capture.ser.az'
    cli_archive.write_bytes(before)
    subprocess.run([cli, str(cli_archive), '-d', '--keep', '--threads=2', '--progress=0'], check=True,
                   stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert (cli_dir / 'capture.ser').read_bytes() == data
    subprocess.run([cli, str(source), '-c', '--keep', '--threads=2', '--progress=0'], check=True,
                   stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    call('decompress', Path(str(source) + '.az'), root / 'from-cli.ser')
    assert (root / 'from-cli.ser').read_bytes() == data
    # C, not C++, client compiles and runs through the exact public header.
    for args in [('compress', source, root / 'c.az'), ('verify', root / 'c.az', source),
                 ('decompress', root / 'c.az', root / 'c.ser'), ('info', root / 'c.az')]:
        subprocess.run([example, *map(str, args)], check=True)
    assert (root / 'c.ser').read_bytes() == data
    def worker(index):
        target = root / f'parallel-{index}.ser'
        call('decompress', archive, target)
        return target.read_bytes()
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        assert all(value == data for value in pool.map(worker, range(4)))
    assert not list(root.glob('.astrozip-*.tmp'))
assert signal.getsignal(signal.SIGINT) == original_handler
print('SDK C ABI, Unicode, safe publication, errors, C client and CLI interop passed')
