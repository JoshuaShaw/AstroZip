"""Install the SDK component, build a separate pure C client, and run a round trip."""
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

cmake, build, config, source = sys.argv[1:]
build, source = Path(build).resolve(), Path(source).resolve()
with tempfile.TemporaryDirectory(prefix='astrozip-sdk-consumer-') as temporary:
    root = Path(temporary)
    prefix = root / 'installed'
    subprocess.run([cmake, '--install', str(build), '--prefix', str(prefix),
                    '--config', config or 'Release', '--component', 'AstroZipSDK'], check=True)
    project = root / 'project'
    project.mkdir()
    shutil.copy2(source / 'sdk/examples/file.c', project / 'client.c')
    (project / 'CMakeLists.txt').write_text('''cmake_minimum_required(VERSION 3.21)
project(IndependentCClient LANGUAGES C)
find_package(AstroZipCodec 1 CONFIG REQUIRED)
add_executable(client client.c)
target_link_libraries(client PRIVATE AstroZip::Codec)
if(WIN32)
add_custom_command(TARGET client POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
 $<TARGET_FILE:AstroZip::Codec> $<TARGET_FILE_DIR:client>)
endif()
''')
    consumer_build = root / 'build'
    subprocess.run([cmake, '-S', str(project), '-B', str(consumer_build),
                    '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_PREFIX_PATH=' + str(prefix)], check=True)
    subprocess.run([cmake, '--build', str(consumer_build), '--config', 'Release'], check=True)
    candidates = list(consumer_build.glob('client')) + list(consumer_build.glob('client.exe')) + list(consumer_build.glob('Release/client.exe'))
    assert len(candidates) == 1, candidates
    client = str(candidates[0])
    raw = bytearray(178 + 64 * 64)
    raw[:14] = b'LUCAM-RECORDER'
    struct.pack_into('<7I', raw, 14, 0, 0, 0, 64, 64, 8, 1)
    original = root / 'input.ser'
    original.write_bytes(raw)
    archive, restored = root / 'output.az', root / 'restored.ser'
    for args in [('compress', original, archive), ('verify', archive, original),
                 ('decompress', archive, restored)]:
        subprocess.run([client, *map(str, args)], check=True)
    assert restored.read_bytes() == raw and original.read_bytes() == raw
print('Installed SDK imported by independent pure C application successfully')
