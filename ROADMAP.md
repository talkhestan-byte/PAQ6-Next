# PAQ6-Next adaptive-learning roadmap

This roadmap tracks implementation stages for the single PAQ6-Next compression
engine. New predictors are candidates, not automatic additions to the active
archive format.

## Engineering invariants

- Encoder and decoder must make identical deterministic state transitions.
- Existing archive versions remain readable; a new model must use a new format
  version if it changes the bitstream model.
- No model is promoted to the default encoder without reproducible corpus
  evidence.
- Report compression ratio, encode/decode throughput, peak memory and per-class
  results. Include incompressible inputs and small-file overhead.
- Compare against established general-purpose compressors on the same corpus.
- Keep an ablation result for every new expert and router change.

## Stages

- [x] **Online expert routing:** integer-only prequential logarithmic-loss
  learning, per-regime/per-bit gates and fast forgetting after expensive errors.
- [x] **Hierarchical context expert prototype:** bounded hashed 1-, 2-, 4- and
  8-byte context experts with synchronized encoder/decoder updates and
  round-trip tests. Experimental only; not enabled in archive v12.
- [ ] **Context-tree weighting refinement:** replace flat equal-weight expert
  blending with a principled hierarchical probability mixture; measure regret,
  memory and CPU against the current prototype.
- [ ] **Sleeping/dynamic experts:** skip expensive experts when their recent
  expected coding gain cannot justify their compute cost, without changing
  decoder determinism.
- [ ] **Explicit concept-drift detection:** evaluate integer-only Page-Hinkley,
  CUSUM or bounded-window alternatives; reset or decay only affected contexts.
- [ ] **Meta-learning:** adapt router learning rates and context depth from
  online regret, with bounded state and no training data dependency.
- [ ] **Calibration and quantization study:** test probability clipping,
  quantization and mixer precision against actual arithmetic-coded bit cost.
- [ ] **Corpus and ablation benchmark expansion:** use reproducible public
  text, source, structured, numeric, image-like, executable and binary corpora;
  publish per-corpus results and compare with zstd, Brotli, xz and gzip.
- [ ] **Neural predictor feasibility gate:** prototype only if a small,
  deterministic model can beat non-neural experts after accounting for model
  size, memory bandwidth, throughput and decoder cost.
- [ ] **Archive promotion review:** only after all compatibility, corruption,
  streaming, cross-platform and benchmark gates pass; then introduce a new
  archive version while retaining every older decoder.

## Current promotion rule

The hierarchical context prototype is under CI validation. Passing unit tests
proves synchronized round trips, not improved compression. It must pass
controlled A/B corpus benchmarks before it can be wired into a new archive
version.
