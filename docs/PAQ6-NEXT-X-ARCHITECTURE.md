# PAQ6-Next X — Architecture RFC

Status: experimental implementation in progress; P6NX v13 is wired on this branch and awaits CI/runtime validation.

## Objectives

Build a new experimental compression generation evaluated against P6NX v12 and established compressors. Optimize compression ratio first, with explicit speed and memory profiles. No universal compression-ratio guarantee is made.

## Non-negotiable compatibility rules

- Keep existing v1-v12 decoder paths unchanged.
- Preserve the v12 encoder state and decoder semantics as a compatibility baseline; new writes use v13.
- Develop X behind a separate experimental path and archive version. Never silently change v12 bitstream semantics.
- Encoder and decoder must make identical deterministic state transitions. No floating-point, nondeterministic threading, wall-clock inputs, or platform-dependent behavior in the coding path.
- Promote a model only after round-trip, corruption, determinism, memory, and corpus benchmarks pass.

## Findings from the current repository

- The active archive implementation is centralized in `src/archive/archive.cpp`; it contains version-specific encoder states and a v12 state.
- The active v12 ensemble contains 15 predictors, a regime-conditioned mixer, secondary-symbol estimator, and adaptive predictor router.
- `HierarchicalContextExpertModel` exists as an experimental header-only model and is not wired into the archive writer. Its current A/B benchmark is predictor-level, not a complete archive-level comparison.
- CMake builds the core library, CLI, tests, and two benchmark executables. The Python benchmark suite tests the actual CLI against ZIP/Deflate, GZIP, and optional 7-Zip on deterministic synthetic datasets.
- The current benchmark suite does not include WinRAR. A WinRAR adapter and reproducible settings are required before claiming a direct WinRAR comparison.

## Proposed X pipeline

1. **Online stream analysis:** bounded rolling statistics for byte classes, repetition, token boundaries, numeric runs, UTF-8 validity, and regime changes. Avoid a full-file pre-scan by default.
2. **Match and dictionary subsystem:** independently test long-distance match candidates and phrase/token dictionary candidates. Candidate selection must be bounded and deterministic. Evaluate predictive use and explicit reference coding separately.
3. **Specialist prediction:** retain proven v12 specialists and evaluate hierarchical byte-context experts, structured text, numeric, UTF-8, and binary-pattern experts independently.
4. **Hierarchical probability mixer:** combine calibrated specialist probabilities with fixed-point online learning. Separate raw expert skill, regime selection, and final calibration to avoid double-counting evidence.
5. **Coding backend:** initially reuse the current arithmetic coder to isolate model gains. Evaluate alternative range coders as a separate experiment.
6. **Container and integrity:** define a new version only after bitstream design stabilizes. Include explicit codec/profile identifiers, lengths, checksums, and strict bounds. Keep v12 decoding unchanged.

## Profiles

- **Maximum:** strongest models, larger bounded match/dictionary structures, slower adaptation and higher memory allowance.
- **Balanced:** intermediate table sizes and search effort.
- **Fast:** smaller structures and reduced search effort.

All parameters affecting decoding must be identified by the archive profile. The decoder must reject unsupported profiles cleanly.

## Experimental sequence and promotion gates

### X0 — Baseline and instrumentation
- Record compiler/build settings and machine characteristics.
- Run all existing tests and archive-level benchmarks before changing the coding path.
- Add benchmark metadata, repeated-run timing, and corpus manifests.
- Add a WinRAR adapter only after detecting the executable and recording its exact version/options.

### X1 — Match engine
- Implement a bounded deterministic match index with explicit memory budgets.
- Test collisions, stale positions, window boundaries, overlap semantics, and adversarial inputs.
- Compare predictive match modelling with explicit LZ-style references on the same corpus.
- Keep it experimental until total archive size (including metadata) improves without unacceptable decode cost.

### X2 — Hierarchical expert mixer
- Benchmark the existing hierarchical context candidate against v12 using the real archive path, not only raw arithmetic payloads.
- Use ablation tests to measure each expert and context order.
- Calibrate probabilities and measure prequential log-loss as well as final archive bytes.
- Reject complexity that does not yield repeatable gains.

### X3 — Structure and dictionary specialists
- Add one specialist at a time (text/token, numeric, UTF-8, binary structures).
- Use disclosed real corpora plus synthetic edge cases.
- Ensure already-compressed, encrypted, and random data do not cause uncontrolled expansion or resource use.

### X4 — New format candidate
- Freeze a versioned experimental format only after X1-X3 pass.
- Add cross-version, truncation, bit-flip, malformed-header, output-limit, and deterministic-output tests.
- Run Windows and Linux CI and independent encode/decode processes.

## Benchmark protocol

Every result must include corpus manifest, file count, total input bytes, per-class composition, compressor versions and exact settings, archive sizes including metadata, encode/decode time, throughput, peak memory, CPU details, byte-for-byte round-trip status, and repeated timing medians.

Synthetic results must be labelled synthetic. Real-corpus results must disclose corpus composition. Compare X, v12, WinRAR, and 7-Zip under documented settings. Report per-class and size-weighted results; do not imply a universal average.

## Initial engineering decisions

- Preserve v12 and its decoder as the control group.
- Keep X in a dedicated branch and experimental namespace.
- Favor bounded memory and deterministic single-stream coding first; explore parallelism separately.
- Prioritize archive-level gains over predictor-only scores.
- Accept no performance claim without reproducible measurements.
