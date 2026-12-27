# PAQ6-Next calibration test corpus

Generate the reproducible test files on the Windows computer where you installed PAQ6-Next:

```powershell
py -3 .\generate_test_corpus.py --size-mib 16
```

This creates `paq6next-test-corpus` with ten deliberately different cases:

| File | What it stresses | Expected classification challenge |
|---|---|---|
| 01_repetitive_csv.csv | Very repetitive tabular text | PAQ should be considered; excellent compression potential |
| 02_nested_jsonl.jsonl | Semi-structured, varying records and nested fields | Structured data with moderate local variation |
| 03_multilingual_utf8.txt | Persian, Arabic, Greek, Chinese and English UTF-8 | Multilingual text and byte-level structure |
| 04_source_code.cpp | Repeated syntax, identifiers and punctuation | Source-code contexts |
| 05_mixed_entropy.bin | Alternating repeated blocks and random bursts | Non-stationary entropy; tests sampling quality |
| 06_raw_pixel_pattern.bin | Correlated raw pixel-like bytes | Binary data with spatial/local regularity |
| 07_random_bytes.bin | Deterministic pseudo-random bytes | Near-incompressible high entropy |
| 08_precompressed_zip.zip | ZIP containing both random and structured payloads | Container signature should be recognized |
| 09_header_then_random.dat | Repetitive header followed by random body | Detects classifiers that inspect only the file beginning |
| 10_sparse_300MiB.bin | Sparse 300 MiB file | Exercises the large-file streaming safety route |

The sparse case is a routing/performance test, not a meaningful compression-ratio test. Do not infer the on-disk allocated size from its logical file size.

## Test procedure

1. Install the latest **Setup** artifact from the matching GitHub Actions run.
2. Run each file separately through the dashboard's automatic compression.
3. Do not rename the files; the original extension is part of the Auto-classifier test.
4. Save the archive and note the values shown in the technical-details card.
5. For each case, extract the archive and confirm that the restored file is byte-for-byte identical.
6. Keep the original test files. The application is designed not to delete them.

For the first calibration round, use 16 MiB files. If the machine remains responsive, repeat with `--size-mib 64`. Only then try larger real files. The 300 MiB sparse file is created separately at a fixed size.

## Results to send back

Send one row per file with:

- Exact filename and logical input size in bytes
- CPU model and logical processor count (Task Manager → Performance → CPU)
- Selected engine shown by the app (PAQ or LZMA2)
- Output archive size in bytes
- Compression elapsed time in milliseconds/seconds
- Whether extraction passed byte-for-byte verification
- Any warning/error and whether the file was actually random, compressed, text, image, etc.

Do not send confidential business files. The generated corpus is synthetic and contains no mine records. These measurements will be used to fit and validate a machine-specific time/size estimator; a single computer's results must not be presented as universal performance figures.
