# at3_standalone

ATRAC3 and ATRAC3plus decoders from [FFmpeg](https://ffmpeg.org), as extracted
into a standalone library by [PPSSPP](https://github.com/hrydgard/ppsspp)
(`ext/at3_standalone`, commit `e125f0007aa663a98cbe64de060fff2869d41044`).

**Licence: GNU LGPL 2.1 or later** (see `COPYING.LGPLv2.1` and each file's
header), unlike the rest of this repository, which is MIT.

The upstream files are unmodified. `shim/` replaces the three PPSSPP headers
they include (build configuration, logging, aligned allocation); the SIMD
paths are off. `aac_defines.h`, which nothing includes, and the upstream
`CMakeLists.txt` are left out. `src/atrac_codec.cpp` adapts the decoder to
psprecomp's `psp_atrac_codec` interface.

To update: copy the same files from a newer PPSSPP commit and change the
commit above.
