# PAQ6-Next

A cross-platform experimental predictive compressor inspired by the PAQ6/KGB architecture.

**Initial target:** Windows 10 and Windows 11 (x64).  
**Planned portability:** Linux, Android (NDK), and potentially iOS through the same platform-independent C++ core.

> Status: experimental. The project creates and extracts its own P6NX v7 container. It is not compatible with PAQ6/KGB archives. Benchmark results are synthetic and must not be generalized to all files.

## Current capabilities

- Portable C++20 compression core and 32-bit arithmetic coder.
- Adaptive global, first-order, second-order and hashed fourth-order byte-context estimators.
- Deterministic word/token-context predictor. ASCII letters, digits and underscore plus UTF-8 bytes form tokens; punctuation and whitespace delimit them. No locale-dependent tokenization is used.
- Run-length and hashed long-range match predictors.
- Fixed-point logistic gradient mixing and context-conditioned secondary symbol estimation (SSE).
- P6NX v7 writer with original size, payload size, version/flags and CRC-32 integrity check.
- Decoder compatibility paths for P6NX v1 through v6.
- CLI commands for file compression and extraction.
- Automated round-trip, legacy compatibility, malformed-input and deterministic mutation tests on Windows and Ubuntu.
- A deterministic synthetic benchmark executable reporting archive size and encode/decode time.

P6NX v7 combines seven predictors: global, first-order byte context, second-order byte context, run-length, long-range match, fourth-order byte context and word/token context.

## Command line

Build with CMake, then:

```powershell
.\build\Release\paq6next.exe c input.bin output.p6nx
.\build\Release\paq6next.exe d output.p6nx restored.bin
.\build\Release\paq6next.exe --version
```

The decompressor enforces a default 1 GiB output limit. The current model is experimental and may expand some inputs, especially already-compressed files. Run `paq6next_benchmark` to measure the included synthetic datasets; these results are not a substitute for testing your own files or a direct ZIP/7z comparison.

## Benchmark

Build target `paq6next_benchmark` and run it to measure deterministic repeated-byte, text, CSV-like, JSON-like and random-byte datasets. It verifies every benchmark round-trip and reports input/archive sizes plus encode/decode times. These are synthetic measurements, not comparisons against ZIP/7z and not claims of a general compression ratio.

## P6NX container (v7 writer, v1-v6 reader)

All integer fields are little-endian. The fixed header is 28 bytes:

| Offset | Size | Field |
|---:|---:|---|
| 0 | 4 | Magic: `P6NX` |
| 4 | 2 | Format version: 7 for new archives; versions 1 through 6 remain readable |
| 6 | 2 | Flags: reserved, must be zero |
| 8 | 8 | Original size |
| 16 | 8 | Arithmetic payload size |
| 24 | 4 | CRC-32 of original data |
| 28 | variable | Arithmetic-coded payload |

Version 1 uses first-order prediction; version 2 adds second-order prediction; version 3 adds adaptive SSE calibration; version 4 introduced logistic gradient mixing; version 5 added long-range matching; version 6 adds a hashed fourth-order byte-context predictor; version 7 adds the word/token-context predictor. All previous decode paths are retained.

The container is not compatible with KGB or PAQ6 archives. CRC-32 detects accidental corruption; it is not a cryptographic integrity mechanism.

## Design goals

- Richer adaptive context models and specialized predictors.
- Gradient-trained context mixing and secondary symbol estimation.
- A stable library boundary so Android/iOS front ends can reuse the same core.
- Reproducible tests and benchmarks before performance claims.
- Future streaming I/O to avoid loading entire files into memory.

## Build

Requirements: CMake 3.24+, a C++20 compiler (Visual Studio 2022 17.4+ recommended on Windows).

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\paq6next.exe --version
```

## Compatibility and licensing

The implementation documents its own P6NX format and does not claim PAQ6/KGB archive compatibility. Similar prediction techniques alone do not guarantee compatibility.

If code is copied or adapted from KGB/PAQ6, preserve its applicable GPL notices and comply with the upstream license. The final license and attribution files must match the exact upstream source used.

## Development stages

1. Portable project skeleton and build checks.
2. Tested arithmetic coder and bitstream primitives.
3. Predictor/model interfaces and run-length model.
4. Adaptive mixers and SSE.
5. P6NX archive format, CLI compression/decompression and integrity checks.
6. Compatibility fixtures, fuzzing and benchmarks.
7. Windows packaging; later Android NDK integration.
