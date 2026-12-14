# LZMA SDK: the 7z decoder

These files are the 7z decoder from the LZMA SDK 26.06 by Igor Pavlov
(https://www.7-zip.org/sdk.html, downloaded as `lzma2606.7z` from
https://github.com/ip7z/7zip/releases/download/26.06/lzma2606.7z, SHA-256
`1d9da340870b12712e9068be178a4436fbad785486b62aed6e2aa88ea1e3bb65`), copied unchanged from its `C/`
folder: the files that `C/Util/7z/makefile` builds `7zDec` from, without `7zMain.c`.

The LZMA SDK is in the public domain; see `lzma-sdk.txt` (the SDK's `DOC/lzma-sdk.txt`).

`win32/sevenzip.cpp` uses it to read `.7z` archives (`zipdisk.cpp`). The files are compiled as C,
without the precompiled header, with `Z7_PPMD_SUPPORT` and `Z7_EXTRACT_ONLY` defined, as the SDK's
makefile does. Supported: LZMA, LZMA2, PPMd and Copy, with the BCJ, BCJ2, ARM, ARMT, ARM64, PPC,
SPARC, IA64, RISCV and Delta filters. Not supported by the SDK's C decoder: encrypted archives,
Deflate, Deflate64 and BZip2 inside a 7z, and archives split into volumes (`.7z.001`).

To update: replace these files with the same ones from a newer SDK and change the version above.
