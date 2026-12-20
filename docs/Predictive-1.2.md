# AstroZip 1.2 development preview

This update adds independent two dimensional prediction to the existing rANS codec. It retains decoders for IDs 0–4.

## Container extension

Integer-capable plans now advertise AZ 1.2 and RequiredFeatures=3. Bit 0 retains the rANS requirement. New bit 1 requires predictive rANS support. The header and footer version words match. Old readers reject the required features. STORE-only plans still use AZ 1.0.

CodecID 5, CodecVersion 1 supports word sizes 1 and 2. BlockFlags bit 0 describes big endian words when size is 2. The payload consists of U32 little endian column count, U8 right shift, then an unchanged codec-4 rANS payload of the transformed raw bytes. Column count must be nonzero and shift must be less than 8 times the word size.

The shift is the number of common trailing zero bits, capped at word bits minus one. Divide original unsigned words by 2^shift exactly. Each block resets row geometry. For block-local word i, the predictor is zero in its first row or first column. Otherwise predict floor((left + above + 1)/2). Encode (word - prediction) modulo 2^wordbits. Decode sequentially, adding the same prediction modulo the word range. Then validate each recovered word fits in wordbits-shift and shift it left. Restore original byte order. No floating-point calculations or lossy steps occur.

Primary simple integer FITS images with BITPIX 8/16 and at least two axes supply NAXIS1 as the row width. Unsupported image layouts, floating images and other formats keep their existing selection. No cross-file dependence.

## Selection and performance

Existing candidates use a 64 KiB prefix. For eligible image blocks, compare the previously selected candidate with predictive rANS over up to 1 MiB. Select prediction when its sampled output is over approximately 1% smaller. If final compressed output does not shrink the raw block, use STORE. Sampling does not guarantee optimal size for every block.

The 10 supplied 60-second QHY163M LIGHT frames total 328032000 bytes. Full .az output decreased from 164966081 to 149753421 bytes (9.22% smaller). Each new archive uses 8 predictive image blocks and 2 Zstd metadata blocks. Both the 10 new archives and 10 archives from 1.1 restored in separate directories with matching SHA256.

One Linux run, 8 workers, GCC -O2 test build:
- 1.1 encode including mandatory verification: 1.426 seconds.
- 1.2 encode including mandatory verification: 3.810 seconds.
- 1.2 restore including reread verification: 2.436 seconds.
- 1.2 restore of 1.1 archives: 0.958 seconds.

These are single runs with filesystem caching and are not Windows performance predictions. The update improves size and costs additional CPU time. Do not describe it as an overall speed improvement.

Unit vectors, malformed predictor headers, endian order, partial rows, automatic selection, original CLI integration and integrity tests passed on Linux. Windows and macOS compilation of 1.2 remain unverified. Original 1.1 Windows results do not validate this update.

## Upgrade

Merge src/, tests/, CMakeLists.txt and test-build.sh into the existing project. Preserve local .vscode settings and the builtin-baseline added to vcpkg.json. Reconfigure CMake and rebuild Release. Run CTest. No CLI option changes are required. Existing archives are not automatically recompressed. Keep earlier dev source for reproducibility.
