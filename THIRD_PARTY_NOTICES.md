# Third-party notices

AstroZip-maintained material is offered under the root MIT LICENSE to the extent
its copyright holders can license it. Existing third-party rights remain intact.
This file records the targeted source review of 2026-12-20; it does not replace
actual-version notices when distributing linked third-party libraries.

## Bitshuffle transpose acknowledgement (source-distribution notice)

Copyright (c) 2014 Kiyoshi Masui (kiyo@physics.ubc.ca).

The three-stage 8x8 transpose in src/block_transforms.hpp uses the same operation
sequence, shifts and masks as TRANS_BIT_8X8 in Bitshuffle's src/bitshuffle_core.c.
We conservatively retain its MIT copyright and complete permission/disclaimer
text in licenses/bitshuffle-MIT.txt. This acknowledges a reviewed source match,
not a claim that a historical import was proven or that the entire Bitshuffle
package is linked or bundled. The surrounding AZ code has a different C++ layout,
indexing and block wrapper. Preserve this file and the accompanying license.

- https://github.com/kiyo-masui/bitshuffle/blob/master/src/bitshuffle_core.c
- https://github.com/kiyo-masui/bitshuffle/blob/master/LICENSE

## rANS comparison reference

Fabian 'ryg' Giesen's rans_byte.h labels itself public domain (2014):
https://github.com/rygorous/ryg_rans/blob/master/rans_byte.h .
It was reviewed for the standard byte-rANS recurrence, normalization and state
bounds. A historical code import is not established. This is a comparison
reference, not a claim of authorship of AstroZip or a license substitution.
See docs/Source-Provenance.md for the scope and remaining limits.

## External libraries (not vendored implementations in this source package)

| Library | Upstream license route | When distributing the library/linked binary |
| --- | --- | --- |
| BLAKE3 | CC0-1.0 OR Apache-2.0 OR Apache-2.0 WITH LLVM-exception | Record chosen route and preserve applicable actual-version notices. |
| Zstandard | BSD-3-Clause route available | Preserve copyright, terms, disclaimer and no-endorsement conditions. |
| Expat | MIT | Include applicable copyright and license text. |
| zlib | Zlib | Preserve applicable notices; do not misrepresent source or modifications. |
| CFITSIO | CFITSIO/NASA main license plus file-specific terms | Preserve actual package notices and review included subcomponents. |
| Qt 6 (shared desktop GUI) | LGPL-3.0 route for Core, Gui and Widgets, plus component notices | Link shared Qt; preserve license texts, matching source and replacement rights. See README-Desktop.md and the package's Qt-NOTICE.txt. |

Source references:
https://github.com/BLAKE3-team/BLAKE3#licenses
https://github.com/facebook/zstd/blob/dev/LICENSE
https://github.com/libexpat/libexpat/blob/master/expat/COPYING
https://zlib.net/zlib_license.html
https://heasarc.gsfc.nasa.gov/docs/software/fitsio/c/f_user/node9.html

These upstream references are not a completed binary-release license bundle.
The installed-version collection script from the preparation package remains
useful for binary distribution; it is not needed just to publish these project
sources without vendoring the external library implementations. Any future
vendoring must preserve original notices at the time the sources are imported.
The optional LLVM-only test build and platform compiler runtimes require a
separate actual-artifact review if their binaries are distributed.
