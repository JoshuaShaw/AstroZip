# Targeted source provenance review — 2026-12-20

This replaces the preparation ledger for the four named implementations. The
review is complete within the scope below; historical line-level provenance
and a universal absence of matching code cannot be certified by web search.
The source was supplied iteratively through AI-assisted development; that fact
is not by itself proof of originality or third-party clearance.

| Area | Actual comparison | Finding and disposition |
| --- | --- | --- |
| rans.hpp / rans_entry.hpp | Read alongside Fabian Giesen's public-domain rans_byte.h; compare state bound, recurrence, byte normalization, encoding API and model/header layout. | Core arithmetic is the byte-rANS construction; AZ has its own table storage/normalization, container layout and validation. No restrictive third-party source identified in this comparison. Record the public-domain reference, without inventing an import history. |
| block_transforms.hpp shuffle | Compare with Bitshuffle TRANS_BIT_8X8. | Same three stages with shifts 7/14/28 and corresponding masks and XOR/shift operations. Treat as a conservative attribution obligation: retain Kiyoshi Masui's full MIT notice. This remains compatible with project MIT licensing. |
| predict.hpp | Read reversible rounded left/top average, modular residuals and zero-bit shift; search distinctive source expressions. | No identifiable external implementation match established in the searched sources. Do not describe this as JPEG-LS, H.265 or a bundled predictor library. No additional source-code license requirement identified by this limited review. |
| crc_utilities.hpp | Compare common Castagnoli table/recurrence with RFC 3720 Appendix B context and published portable implementations; examine x86 intrinsics against Intel documentation. | Generated table rather than a copied literal table; ordinary polynomial update and compiler intrinsics. No distinctive imported implementation identified. No additional source-code license requirement identified by this limited review; not a claim of global originality. |

## Comparison sources

- Byte-rANS reference: https://github.com/rygorous/ryg_rans/blob/master/rans_byte.h
- Bitshuffle source: https://github.com/kiyo-masui/bitshuffle/blob/master/src/bitshuffle_core.c
- Bitshuffle MIT: https://github.com/kiyo-masui/bitshuffle/blob/master/LICENSE
- CRC specification context: https://www.rfc-editor.org/rfc/rfc3720.html#appendix-B
- Compiler instruction/API context: https://intel.github.io/SDM/instruction/CRC32.html

The upstream pages were reviewed as available on the review date, not pinned
source imports. Searches included the distinctive normalization expressions,
comments, transpose constants and predictor expressions. A search without a
match is not an exhaustive similarity scan or legal finding.

## Limits and release decision

For these named areas, the practical source-distribution action is to retain
the Bitshuffle MIT attribution and reference record; no identified finding
requires changing AstroZip to GPL or altering its archive format. There is no
new algorithm code in this license update. Other project files and external
libraries remain subject to their own rights and notices. No patent review,
legal guarantee, or final binary dependency review is claimed.

Future contributions/imports should record the originating file URL and exact
revision, original author/license, copied/adapted scope and changes. A benchmark,
functional round-trip or compiler test cannot establish licensing provenance.
