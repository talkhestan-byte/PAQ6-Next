# PAQ6-Next

A cross-platform experimental predictive compressor inspired by the PAQ6/KGB architecture.

**Initial target:** Windows 10 and Windows 11 (x64).  
**Planned portability:** Linux, Android (NDK), and potentially iOS through the same platform-independent C++ core.

> Status: experimental. The project creates and extracts its own P6NX v13 container. It is not compatible with PAQ6/KGB archives. Benchmark results are synthetic and must not be generalized to all files.

## Current capabilities

- Portable C++20 compression core and 32-bit arithmetic coder.
- Adaptive global, first-order, second-order and hashed fourth-order byte-context estimators.
- Deterministic word/token-context predictor. ASCII letters, digits and underscore plus UTF-8 bytes form tokens; punctuation and whitespace delimit them. No locale-dependent tokenization is used.
- Run-length and hashed long-range match predictors.
- Differential byte-transition predictor conditioned on the previous byte and bit position.
- Fixed-point logistic gradient mixing and context-conditioned secondary symbol estimation (SSE).
- P6NX v13 writer with original size, payload size, version/flags and CRC-32 integrity check.
- Decoder compatibility paths for P6NX v1 through v13, with an isolated v12 decoder retained for existing archives.
- Bounded-memory streaming compression and extraction in the CLI and C++ archive API.
- Automated round-trip, legacy compatibility, malformed-input and deterministic mutation tests on Windows and Ubuntu.
- A deterministic synthetic benchmark executable reporting archive size and encode/decode time.

P6NX v12 (legacy) combines fifteen predictors: the thirteen v11 predictors plus numeric-field and UTF-8 byte-structure specialists. Six regime-conditioned mixer banks remain, while a new online expert router evaluates each predictor separately for each data regime and bit position using exponentially smoothed prequential logarithmic loss, the same probability objective that determines arithmetic-coded bit cost. Its integer-only fixed-point estimate starts from the neutral one-bit baseline, rewards experts that reduce code length, and quickly forgets experts after expensive surprises to react to local distribution drift. Weak or unproven predictions are shrunk toward 0.5; the router and mixers are updated identically by encoder and decoder using integer-only arithmetic. This is a deterministic online expert-selection layer, not a file-extension guess or a full-file pre-scan.

## Command line

Build with CMake, then:

```powershell
.\build\Release\paq6next.exe c input.bin output.p6nx
.\build\Release\paq6next.exe d output.p6nx restored.bin
# Optional: raise the default 1 GiB extraction safety limit
.\build\Release\paq6next.exe d output.p6nx restored.bin 10737418240
.\build\Release\paq6next.exe --version
```

The decompressor enforces a default 1 GiB output limit. Pass a larger `max-output-bytes` value as the fifth CLI argument when extracting a trusted large archive. The current model is experimental and may expand some inputs, especially already-compressed files. Run `paq6next_benchmark` to measure the included synthetic datasets; these results are not a substitute for testing your own files or a direct ZIP/7z comparison.

## Performance and memory notes

- Large adaptive context tables use a two-byte probability cell instead of the four-byte general-purpose model object. The compact cell is tested against the original shift-5 model over one million deterministic updates.
- The second-order and fourth-order tables each use 1 MiB rather than approximately 2 MiB; the word-context table uses 64 KiB rather than approximately 128 KiB; the first-order table uses 4 KiB rather than approximately 8 KiB. Together these changes save about 2.06 MiB per active archive model set on platforms where the original model object occupies four bytes.
- Fourth-order and word-context hashes are cached and recomputed only when a complete input byte changes the context, avoiding repeated hash work for each bit.
- The v9 structured-text predictor uses a 128 KiB compact context table. The rolling-history match-continuation predictor uses a 64 KiB byte ring plus a 65,536-entry heap-allocated context table (about 1 MiB); the table is heap-backed so the enlarged model does not consume the Windows thread stack.
- The v10 sparse long-context predictor adds a 32,768-context compact table (about 512 KiB). The multi-candidate match predictor uses a 64 KiB byte ring and 32,768 entries holding four 64-bit occurrence positions (roughly 1.25 MiB, implementation alignment dependent). Both match tables are heap-backed; memory remains bounded independently of input size.
- The v11 data-regime predictor uses 12,288 compact probability cells (about 24 KiB) and a 256-byte rolling profile window. Six separate mixer banks are small fixed-size adaptive weight sets. The v12 numeric and UTF-8 specialists use bounded hashed context tables; the expert router stores a small fixed skill-gate table for each regime, bit position and predictor. P6NX v13 adds a deterministic three-byte match index with a 1 MiB history ring and four candidate positions per hash bucket, plus a conservative successor-byte predictor. Its index storage is heap-backed and bounded independently of input size.
- CRC-32 now uses a 256-entry lookup table instead of eight polynomial steps per byte.
- Streaming compression and extraction process input/output in 64 KiB buffers. Predictor, mixer and arithmetic-coder state remains alive across chunk boundaries, so chunking does not reset or alter the coding sequence.
- Streaming compression writes a placeholder header and patches the existing 28-byte P6NX header after payload size and incremental CRC-32 are known. No additional header fields are needed; the output stream must be seekable.
- Streaming extraction reads only the declared payload length, detects truncated payloads, rejects trailing data, verifies CRC-32, and writes through a bounded output buffer. The CLI writes to a temporary file and publishes it only after successful verification.
- The in-memory span-based APIs remain available. The streaming CLI does not keep the complete source, archive payload or restored output in RAM; memory use is bounded by the fixed model tables and I/O buffers rather than file size.

## Benchmark suite

The repository includes two benchmark levels:

- `paq6next_benchmark`: a quick C++ synthetic smoke benchmark.
- `benchmarks/benchmark_suite.py`: a reproducible file-based evaluation suite that runs the actual streaming CLI on 10 deterministic data classes (text, CSV, JSON, XML/HTML, source code, logs, numeric records, raw pixel-like data, opaque binary and random bytes). It compares P6NX with Python ZIP/Deflate level 9 and GZIP level 9, automatically includes 7-Zip level 9 when `7z` or `7zz` is installed, and includes WinRAR RAR5 maximum mode when the console executable `Rar.exe` is found.

After building, run from the repository root:

```powershell
# Windows
python benchmarks/benchmark_suite.py --exe .\build\Release\paq6next.exe --size-mib 1 --output-dir benchmark-results

# Linux
python3 benchmarks/benchmark_suite.py --exe ./build/paq6next --size-mib 1 --output-dir benchmark-results
```

The default corpus uses 1 MiB per dataset; change `--size-mib` to increase or reduce it. The suite verifies byte-for-byte extraction for every method and writes `results.csv` (per-dataset sizes, savings, encode/decode times and throughput), `summary.json`, and `report.md`. It reports both the unweighted average across dataset classes and the size-weighted savings across all input bytes. A negative savings percentage means the output expanded.

ZIP and GZIP comparisons use the documented settings above; optional 7-Zip uses `-mx=9`. Optional WinRAR uses the RAR5 format (`-ma5`) and maximum compression (`-m5`) through the console `Rar.exe`; it is included only when that executable is detected. Each WinRAR archive is extracted and byte-for-byte verified. If either optional tool is unavailable it is clearly marked as skipped. The generated corpus is synthetic and deterministic, not a representative distribution of real user files. Do not describe its averages as a universal compression ratio; for a defensible real-world estimate, run the suite against a disclosed, representative corpus of actual files and report its composition.


## Android test application (APK)

The Android app is a lightweight WebView client for the existing PAQ6-Next desktop dashboard; compression and extraction still run on the computer that hosts the C++ engine. It is not a standalone Android compressor.

1. Build the C++ CLI on the computer and start the dashboard server from the repository root:
   ```bash
   # Linux/macOS
   PAQ6NEXT_ALLOW_REMOTE=1 python3 web/server.py --host 0.0.0.0 --port 8765
   ```
   On Windows PowerShell:
   ```powershell
   $env:PAQ6NEXT_ALLOW_REMOTE="1"
   python web/server.py --host 0.0.0.0 --port 8765
   ```
2. Allow TCP port 8765 through the computer's firewall on a trusted private network.
3. Install the APK, enter the computer's LAN address (for example `http://192.168.1.100:8765`) and connect.
4. Use the Android file picker to select files for compression or extraction.

**Security:** the current dashboard server has no user authentication. Do not expose port 8765 to the public internet or an untrusted network. Use it only on a trusted LAN; add authentication and HTTPS before remote/public deployment.

The Android debug APK is built by GitHub Actions on changes under `android/`. Download it from the latest successful **Android APK** workflow run's artifact named `PAQ6-Next-Android-debug`. Debug APKs are for testing and are not Play Store releases.

## P6NX container (v13 writer, v1-v13 reader)

All integer fields are little-endian. The fixed header is 28 bytes:

| Offset | Size | Field |
|---:|---:|---|
| 0 | 4 | Magic: `P6NX` |
| 4 | 2 | Format version: 13 for new archives; versions 1 through 12 remain readable |
| 6 | 2 | Flags: reserved, must be zero |
| 8 | 8 | Original size |
| 16 | 8 | Arithmetic payload size |
| 24 | 4 | CRC-32 of original data |
| 28 | variable | Arithmetic-coded payload |

Version 1 uses first-order prediction; version 2 adds second-order prediction; version 3 adds adaptive SSE calibration; version 4 introduced logistic gradient mixing; version 5 added long-range matching; version 6 adds a hashed fourth-order byte-context predictor; version 7 adds the word/token-context predictor; version 8 adds differential byte-transition prediction; version 9 adds structured text contexts, rolling-history match continuation and per-bit-position adaptive mixing; version 10 adds sparse long-context and four-candidate match prediction; version 11 adds online data-regime detection and six independently trained mixer banks; version 12 adds numeric-field and UTF-8 structure specialists plus per-regime, per-bit adaptive predictor reliability routing; version 13 adds a bounded three-byte match index and successor-byte specialist under a separate 16-expert router. All previous decode paths are retained.

The container is not compatible with KGB or PAQ6 archives. CRC-32 detects accidental corruption; it is not a cryptographic integrity mechanism.

## Design goals

- Richer adaptive context models and specialized predictors, including differential byte transitions, text structure and match continuation.
- Gradient-trained context mixing and secondary symbol estimation.
- A stable library boundary so Android/iOS front ends can reuse the same core.
- Reproducible tests and benchmarks before performance claims.
- Optional tuning of streaming buffer sizes and performance profiling on large real-world files.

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


## Web dashboard (Windows first)

A Persian RTL browser dashboard is included. It uses a small Python standard-library local bridge to call the existing streaming C++ CLI; it does not replace or modify the compression engine.

1. Build the project with CMake (Release configuration on Windows).
2. Run `run-dashboard.bat` from the repository root.
3. Open `http://127.0.0.1:8765` in your browser.

The dashboard provides file compression and extraction downloads, engine status, and the comprehensive benchmark report. Compressed archives are now retained in the local `web-data/archives` library and can be downloaded or deleted from the browser. A persistent SQLite operation history records successful and failed CLI operations, input/output sizes and elapsed time. The bridge streams uploaded files to disk and invokes the CLI; it does not load the complete input into Python memory. Temporary input and incomplete output files are removed after completion, failure or cancellation. Successful extracted files remain available through the job download endpoint until the dashboard server is restarted.

Security: the service binds to localhost only by default. Remote binding is deliberately disabled unless `PAQ6NEXT_ALLOW_REMOTE=1` is set and a trusted network is used. Do not expose this development service directly to the public internet. Upload limit defaults to 8 GiB and can be changed with `PAQ6NEXT_MAX_UPLOAD`. Extraction retains the CLI's default 1 GiB output safety limit.

The dashboard remains a local-first initial release, not a production deployment service. It supports selecting multiple files or a folder for sequential batch compression/extraction, displays file-by-file queue progress, and can stop the queue after the current file completes. The dashboard now reports actual byte-level progress from the C++ streaming engine, supports immediate cancellation of the active native process, and stops the remaining batch queue after cancellation. Folder selection is packed into one P6PK directory bundle before P6NX compression; relative paths are retained, and extraction validates the bundle paths before producing a ZIP file with the original directory layout. P6PK stores a file count followed by UTF-8 relative paths, 64-bit file lengths and raw file bytes; the outer P6NX CRC protects the complete bundle. The browser ZIP export currently uses classic ZIP32, so folder bundles are limited to 65,535 files and less than 4 GiB total data. The batch queue supports pausing/resuming and reordering or removing pending items. Folder bundles are browser-generated and count toward the configured upload-size limit. Jobs run asynchronously and expose status/progress polling endpoints. Authentication and resumable uploads remain future enhancements. The archive library and operation history are stored under `web-data`; back up this directory to preserve them.

### P6NX v9, v10 and v11 predictor upgrades

The v9 ensemble adds two text-oriented predictors: the original token-history model plus a structured text model that conditions on token prefixes, preceding token identities, token length and separator/UTF-8 byte classes. It also adds a rolling 64 KiB history match-continuation predictor. A repeated three-byte context can select the successor byte at its previous occurrence; confidence is updated as the match continues or diverges. This is a prediction model, not an LZ copy command, and it does not change the arithmetic-coded payload into a reference-based format.

The ten predictors are combined by eight independent fixed-point logistic mixers, one per bit position, followed by the existing SSE calibration. Encoder and decoder use identical deterministic updates. P6NX v1-v11 decode paths remain separate and unchanged. These are experimental model additions; no compression-ratio improvement is claimed until representative file benchmarks confirm it.


P6NX v10 adds a sparse hashed long-context model that combines 5-byte and 9-byte rolling histories in a fixed-size compact table. It also adds a multi-candidate match predictor that retains four recent occurrences for each hashed three-byte context and combines their following-byte predictions with recency-weighted votes. This is still predictive arithmetic coding, not LZ reference emission. v10 is experimental; benchmark results must determine whether the extra memory and CPU cost improve compression on real datasets.

P6NX v11 adds a streaming-safe online data-regime classifier with a 256-byte rolling feature window, a compact regime predictor and six independent mixer banks. P6NX v12 adds two specialist predictors: a numeric-field model conditioned on digit runs, separators and recent bytes, and a UTF-8 structure model that tracks leading/continuation-byte expectations. The v12 adaptive expert router uses per-regime, per-bit exponentially smoothed prequential log-loss to estimate each predictor's contribution to actual coding cost. It shrinks unproven or weak experts toward neutral and forgets quickly after surprising errors to adapt to local distribution shifts. The resulting ensemble has fifteen predictors. Routing is heuristic and online; it does not claim exact MIME/file-format recognition. v1-v11 decoders remain separate and unchanged.

## Experimental hierarchical context experts

The next learning stage adds four bounded hashed context experts using 1-, 2-, 4- and 8-byte histories. They learn in parallel and a deterministic prequential-log-loss router adjusts their influence per bit position. Arithmetic-coder round-trip tests cover empty, repeated, structured and random inputs.

This candidate is not yet enabled in archive v12. It must first demonstrate a reproducible net compression gain that justifies its memory and CPU cost. Existing archive formats and decoders remain unchanged.


### Hierarchical context A/B experiment

A separate model-level benchmark compares the experimental 1/2/4/8-byte
hierarchical context experts against the existing first-order byte-context
model using the same arithmetic coder. It reports arithmetic payload bytes,
encode/decode time and round-trip status on deterministic repeated-byte, text,
CSV, JSON, numeric and random inputs. Run it after building:

```powershell
.\\build\\Release\\paq6next_context_ab_benchmark.exe
```

```bash
./build/paq6next_context_ab_benchmark
```

This is a controlled predictor experiment, not a comparison of complete P6NX
archive versions and not a real-world corpus benchmark. The hierarchical model
must still be evaluated against the full v12 ensemble and representative
corpora before promotion.
