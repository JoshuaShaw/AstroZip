# AstroZip Codec SDK 1.0.0 — C ABI preview

The first standalone developer SDK for embedding AstroZip without launching the
CLI or linking Qt. The implementation is C++20 with a C-compatible public header.

- File compression and decompression using the existing AZ 1.2 engine.
- Full verification, optionally comparing decoded bytes with the original file.
- Structural archive metadata inspection.
- UTF-8 paths, caller-owned error buffers and contained C++ exceptions.
- Input files are always retained; existing destinations are never overwritten.
- CMake source integration or an installed `AstroZip::Codec` target.
- C and Python examples, public header, library, CMake configuration and notices.

SDK calls are synchronous and serialized per SDK instance; each call uses internal
worker threads. This initial API has no stream/random-access interface, progress
callbacks or mid-operation cancellation. Metadata inspection alone is not Full
verification. See the SDK guide for threading, input stability and publication
error behavior. Static source integration is supported; downloads below are shared
libraries with C ABI 1.

Downloads:

- Windows x64: ZIP with `bin/astrozip_codec.dll` and its import library.
- Linux x64: tar.gz, built on Ubuntu 24.04; requires compatible system runtimes.
- macOS Apple Silicon ARM64: tar.gz with the shared library; no Intel build.

The checksum file covers all three SDK archives. GitHub's Source code downloads
at this tag contain the complete matching project source, including SDK and engine.
This is a developer preview, separate from the desktop application's preview.4.
SDK 1.0.0 / C ABI 1, engine 1.4.0-dev, AZ archive format 1.2.

AstroZip and SDK source are MIT licensed; bundled dependencies retain their own
licenses. The SDK has no Qt dependency. Developers remain responsible for embedding
and deploying/signing the library with their own application.

[SDK documentation and examples](https://github.com/JoshuaShaw/AstroZip/blob/sdk-v1.0.0/sdk/README.md)
· [中文接入说明](https://github.com/JoshuaShaw/AstroZip/blob/sdk-v1.0.0/docs/SDK.zh-CN.md)
