# PAQ6-Next

A cross-platform compression project inspired by the PAQ6/KGB architecture.

**Initial target:** Windows 10 and Windows 11 (x64).  
**Planned portability:** Linux, Android (NDK), and potentially iOS through the same platform-independent C++ core.

> Status: early foundation. This repository does not yet contain a complete PAQ6-compatible encoder/decoder. Compatibility and compression performance will only be claimed after verified test vectors and benchmarks.

## Design goals

- C++20 compression core with no Windows-only dependencies.
- Adaptive context models, run-length models, specialized predictors, two adaptive mixers, SSE, and arithmetic coding.
- A command-line interface for Windows first.
- A stable library boundary so Android/iOS front ends can reuse the same core.
- Explicit format/versioning and corruption detection.
- Reproducible tests and benchmarks before performance claims.

## Planned layout

- `include/paq6next/`: public C++ API
- `src/core/`: stream and bit-level primitives
- `src/models/`: context, match, run-length and specialized models
- `src/mixers/`: adaptive mixers
- `src/sse/`: secondary symbol estimation
- `src/coder/`: arithmetic encoder/decoder
- `src/archive/`: container format and checksums
- `src/cli/`: command-line application
- `platform/windows/`: Windows integration
- `platform/android/`: future Android NDK bridge
- `tests/`: unit, round-trip and compatibility tests
- `benchmarks/`: speed and compression-ratio benchmarks
- `docs/`: format and architecture notes

## Build

Requirements: CMake 3.24+, a C++20 compiler (Visual Studio 2022 17.4+ recommended on Windows).

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
.\build\Release\paq6next.exe --version
```

## Compatibility and licensing

The implementation will document exactly which KGB/PAQ6 version and format details it supports. Similar prediction techniques alone do not guarantee archive compatibility.

If code is copied or adapted from KGB/PAQ6, preserve its applicable GPL notices and comply with the upstream license. The final license and attribution files must match the exact upstream source used.

## Development stages

1. Portable project skeleton and build checks.
2. Tested arithmetic coder and bitstream primitives.
3. Predictor/model interfaces and run-length model.
4. Adaptive mixers and SSE.
5. Archive format, CLI compression/decompression, integrity checks.
6. Compatibility fixtures and benchmarks.
7. Windows packaging; later Android NDK integration.
