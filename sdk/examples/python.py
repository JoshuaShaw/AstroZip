"""python python.py /path/to/SDK_LIBRARY compress|decompress INPUT OUTPUT"""
import ctypes as c
from pathlib import Path
import sys

if len(sys.argv) != 5 or sys.argv[2] not in ('compress', 'decompress'):
    raise SystemExit(__doc__)
library = c.CDLL(str(Path(sys.argv[1]).resolve()))
library.astrozip_sdk_abi_version.restype = c.c_uint32
if library.astrozip_sdk_abi_version() != 1:
    raise SystemExit('Unsupported SDK ABI')
operation = getattr(library, 'astrozip_' + sys.argv[2] + '_file')
operation.argtypes = [c.c_char_p, c.c_char_p, c.c_void_p, c.c_void_p, c.c_size_t]
operation.restype = c.c_int
error = c.create_string_buffer(1024)
status = operation(sys.argv[3].encode('utf-8'), sys.argv[4].encode('utf-8'), None, error, len(error))
if status:
    raise SystemExit(f'SDK error {status}: {error.value.decode("utf-8", errors="replace")}')
print('Completed; input retained.')
