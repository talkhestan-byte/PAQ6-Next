# 7-Zip LZMA SDK provenance

- Upstream repository: https://github.com/ip7z/7zip
- Pinned upstream commit: `d3296e39e1f1f92c7b41c0c3848e65640428d42d`
- Scope: only the C LZMA2 encoder/decoder dependency closure will be vendored; no 7-Zip application code.
- The inspected upstream headers for `C/Lzma2Enc.c`, `C/Lzma2Dec.c`, `C/Lzma2Enc.h`, `C/Lzma2Dec.h`, `C/LzmaEnc.c`, `C/LzmaDec.c`, and `C/Precomp.h` identify Igor Pavlov's source as public domain. Preserve each copied file's original notice verbatim.
- This note records the initial license inspection, not a claim that the dependency closure has already been copied or compiled. Before vendoring, inspect every dependency file and retain any additional notices.
