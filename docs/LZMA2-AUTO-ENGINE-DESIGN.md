# LZMA2 engine and automatic codec selection

Status: staged implementation plan. No LZMA2 codec is enabled yet.

## User-facing behavior

Auto is the default selection mode. Users may explicitly choose PAQ6-Next or LZMA2, or request a comparison. The objective is the smallest complete archive (header plus payload) within explicit time and memory limits. A machine scan alone cannot predict compression ratio.

## SDK and licensing

Use the official 7-Zip LZMA SDK C implementation, not a shell-out to an installed executable. Vendor only the dependency closure needed for single-thread LZMA2 encode/decode, retain source notices, and pin the upstream commit. See `third_party/7zip-lzma-sdk/UPSTREAM.md`. Do not vendor the 7-Zip application.

## P6NX v13 and v14 compatibility

The existing main branch writes v12; the separate v13 work remains isolated in its own branch/PR. The LZMA2 branch starts from main and must not silently import that unmerged work. The v14 implementation must preserve every existing v1-v13 decoder path. Keep the 28-byte header. For v14 only, flags bits 0..1 identify codec (`0` PAQ, `1` raw LZMA2), bits 2..4 identify profile (`0` Balanced, `1` Maximum, `2` Fast), and all other bits must be zero. Existing fields retain their offsets and meaning. LZMA2 dictionary properties must be bounded and validated before allocation. Codec dispatch is determined by archive metadata, never file extension.

## Auto policy

Inspect available memory, architecture, CPU concurrency, input size and a bounded sample without loading the entire input. Reject profiles that exceed a configured memory budget with safety margin. For seekable files, trial-encode identical deterministic sample windows with both codecs; include framing overhead and use a conservative confidence margin. If evidence is inconclusive, use an explicit fallback and report that choice. Non-seekable input skips trials. Final encoding uses one codec only; no default codec chaining. Write to a temporary archive and publish only after successful completion.

## Required validation

- Raw LZMA2 round-trip and independent 7-Zip interoperability.
- Fixed v1-v13 fixtures remain readable and unchanged.
- v14 PAQ/LZMA2 round-trips, deterministic output, invalid flags/codec/profile, truncation, trailing bytes, CRC errors, output limit and dictionary cap.
- Streaming and in-memory paths; Windows and Linux CI.
- Archive-level comparison against PAQ6-Next, 7-Zip and WinRAR with exact settings, total archive size, time and peak memory. Synthetic and real-file corpora must be reported separately.
- Auto becomes default only after disclosed representative corpora and resource tests pass.

## Stages

1. Pin and vendor the minimal official SDK dependency closure.
2. Implement bounded LZMA2 adapter and unit tests.
3. Add v14 metadata and decoder dispatch while preserving old readers.
4. Add CLI engine/profile selection, Auto and compare.
5. Add dashboard and benchmark reporting.
6. Enable Auto default only after all gates pass.
