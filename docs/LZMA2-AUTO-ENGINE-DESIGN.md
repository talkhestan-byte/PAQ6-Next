# LZMA2 engine and automatic codec selection

Status: implementation plan; no LZMA2 codec is enabled by this document.

## User-facing behavior

The default mode is `Auto`. The user may explicitly select `PAQ6-Next` or `LZMA2`, and may request a comparison run. Auto is responsible for selecting the codec and its resource profile without requiring the user to understand codec internals.

The optimization objective is the smallest complete archive (header + payload), subject to the configured memory and time budgets. The application must not claim that a machine scan alone predicts compression ratio.

## Codec implementation

Use the C LZMA2 encoder/decoder from the official 7-Zip LZMA SDK, not a shell-out to an installed 7-Zip executable. The SDK C sources identify the LZMA2 encoder as public domain in their source headers. Vendor only the required SDK files, retain their upstream notices, record the exact upstream commit, and add a third-party attribution/license note. Do not copy the full 7-Zip application.

LZMA2 payloads in P6NX are raw LZMA2 streams with a fixed, documented property/dictionary profile stored in the v14 codec metadata. The decoder must enforce a strict maximum dictionary size before allocation.

## P6NX v14 container

Keep the existing 28-byte header layout and all v1-v13 readers unchanged. In v14 only, define the existing 16-bit flags field as:
- bits 0..1: codec id (`0 = PAQ6-Next v13 model stream`, `1 = raw LZMA2`);
- bits 2..4: compression profile (`0 = Balanced`, `1 = Maximum`, `2 = Fast`);
- all remaining bits reserved and required to be zero.

The original-size, payload-size and CRC-32 fields retain their existing offsets and meaning. The codec id and profile are part of the archive contract; extraction never guesses the codec from the file extension or current application settings. A v14 decoder rejects unknown codec ids, profiles, reserved bits, oversized dictionaries, truncated streams, trailing bytes, and checksum mismatches.

Version 13 and older continue to require flags == 0 and use their existing decoder paths. Do not rewrite or migrate old archives.

## Auto selection policy

1. Inspect available physical/commit memory, process architecture, CPU concurrency, input size, and a bounded prefix sample. This scan must not read the entire file into memory.
2. Select only candidate profiles that fit an explicit memory budget with a safety margin. LZMA2 dictionary size is bounded by the selected profile and system budget.
3. For seekable files, optionally run bounded trial encodes on deterministic sample windows with both codecs. Include sample framing overhead in the estimate and use the same sample windows for both engines. Do not use sample results as a guarantee.
4. Choose the estimated smaller total archive only when the estimated difference exceeds a conservative confidence margin. Otherwise use the configured Auto fallback (PAQ6-Next or LZMA2) and report that the estimate was inconclusive.
5. The final encode is a single codec stream. Do not chain PAQ output into LZMA2 or vice versa by default: that costs time and memory and can increase size.
6. If resource limits change during encoding, stop safely and remove the incomplete temporary archive. Never publish a partial archive.

For non-seekable input, skip trial encoding and use bounded online heuristics or the configured fallback. Auto decisions must be logged in benchmark metadata for reproducibility.

## Validation gates

- Round-trip and independent 7-Zip interoperability for raw LZMA2 payloads.
- v1-v13 fixed fixtures remain byte-for-byte unchanged and readable.
- v14 PAQ and LZMA2 round-trips, deterministic output, malformed flags, unknown codec/profile, truncated payload, trailing data, CRC mismatch, output limit and dictionary-allocation limit tests.
- Streaming and in-memory APIs exercise both codecs.
- Windows and Linux CI; 32-bit/64-bit size-bound tests where supported.
- Archive-level comparisons against PAQ6-Next v13, 7-Zip LZMA2 and WinRAR, reporting total archive bytes, encode/decode time, peak RSS, CPU and exact settings.
- No default Auto policy is promoted until disclosed real-file corpora show its selection quality and resource behavior. Synthetic data is reported separately.

## Implementation stages

1. Vendor and isolate the minimal official SDK C sources and verify the exact license notices.
2. Add a small LZMA2 adapter with explicit dictionary/memory limits and independent unit tests.
3. Add v14 codec metadata and dispatch while preserving v1-v13 decoder paths.
4. Add explicit CLI codec/profile options and the Auto policy.
5. Add dashboard controls, diagnostics and benchmark reporting.
6. Enable Auto by default only after all validation gates pass.
