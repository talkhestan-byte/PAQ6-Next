#!/usr/bin/env python3
"""Generate a deterministic, varied corpus for PAQ6-Next Auto-routing and calibration tests."""
from __future__ import annotations
import argparse, json, random, zipfile
from pathlib import Path

SEED = 0x50364E58

def repeated(pattern: bytes, size: int) -> bytes:
    return (pattern * (size // len(pattern) + 1))[:size]

def write_random(path: Path, size: int, rng: random.Random) -> None:
    with path.open("wb") as f:
        remaining = size
        while remaining:
            chunk = min(1024 * 1024, remaining)
            f.write(bytes(rng.getrandbits(8) for _ in range(chunk)))
            remaining -= chunk

def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--size-mib", type=float, default=16.0, help="Target size per uncompressed test file (default: 16 MiB)")
    ap.add_argument("--output-dir", default="paq6next-test-corpus")
    args = ap.parse_args()
    if args.size_mib <= 0 or args.size_mib > 2048:
        ap.error("--size-mib must be > 0 and <= 2048")
    size = int(args.size_mib * 1024 * 1024)
    out = Path(args.output_dir).resolve()
    out.mkdir(parents=True, exist_ok=True)
    rng = random.Random(SEED)

    # Highly compressible, repetitive structured text.
    rows = (b"2026-12-27,truck-014,customer-0027,125.750,delivered,north-yard\\n")
    (out / "01_repetitive_csv.csv").write_bytes(repeated(rows, size))

    # Semi-structured records with varying keys, values and nesting.
    json_lines = []
    for i in range(50000):
        record = {"id": i, "truck": f"T-{i % 173:03d}", "customer": f"C-{(i * 19) % 997:04d}",
                  "tons": round((i % 10000) / 37.0, 3), "status": ("loaded", "weighed", "delivered")[i % 3],
                  "sensor": {"vibration": round((i % 127) / 11.0, 4), "flags": [i % 2, i % 5 == 0]}}
        json_lines.append(json.dumps(record, separators=(",", ":")))
    (out / "02_nested_jsonl.jsonl").write_bytes(repeated(("\\n".join(json_lines) + "\\n").encode(), size))

    # UTF-8 multilingual and mixed-script text.
    multilingual = ("گزارش تولید معدن زرین ماسه؛ کامیون، باسکول، مصالح و دانه‌بندی. "
                    "مرحلهٔ بارگیری و تخلیه ثبت شد. Ελληνικά 中文 العربية فارسی English.\\n").encode()
    (out / "03_multilingual_utf8.txt").write_bytes(repeated(multilingual, size))

    # Source-like text with repeated syntax and identifiers.
    code = (b"template<class T> struct Record { T value; unsigned id; };\\n"
            b"static constexpr unsigned update(unsigned p, bool bit) { return p + (((bit ? 65535u : 0u) - p) >> 5u); }\\n")
    (out / "04_source_code.cpp").write_bytes(repeated(code, size))

    # Long runs plus short random bursts: deliberately non-stationary / mixed entropy.
    mixed = bytearray()
    while len(mixed) < size:
        mixed.extend(b"ZERO-BLOCK-" * 8192)
        mixed.extend(bytes(rng.getrandbits(8) for _ in range(8192)))
    (out / "05_mixed_entropy.bin").write_bytes(bytes(mixed[:size]))

    # Pixel-like binary with local spatial regularity.
    pixels = bytearray(size)
    for i in range(size):
        x, y = i % 1024, i // 1024
        pixels[i] = ((x // 16) * 5 + (y // 8) * 3 + (x // 128)) & 255
    (out / "06_raw_pixel_pattern.bin").write_bytes(pixels)

    # Deterministic opaque/random data; expected to be near incompressible.
    write_random(out / "07_random_bytes.bin", size, rng)

    # Same source represented as an already-compressed container.
    with zipfile.ZipFile(out / "08_precompressed_zip.zip", "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        zf.write(out / "07_random_bytes.bin", arcname="random_payload.bin")
        zf.write(out / "01_repetitive_csv.csv", arcname="structured_payload.csv")

    # A file with a low-entropy prefix and high-entropy body tests distributed sampling.
    with (out / "09_header_then_random.dat").open("wb") as f:
        f.write(b"PAQ6NEXT-CALIBRATION-HEADER\\n" * 4096)
        write_random_to_stream(f, max(0, size - f.tell()), rng)

    # A sparse file tests large-file routing without filling the disk.
    with (out / "10_sparse_300MiB.bin").open("wb") as f:
        f.truncate(300 * 1024 * 1024)

    print(f"Created 10 cases in: {out}")
    print("Record the actual input size, selected engine, output size, elapsed time and round-trip result for each.")
    return 0

def write_random_to_stream(stream, size: int, rng: random.Random) -> None:
    remaining = size
    while remaining:
        chunk = min(1024 * 1024, remaining)
        stream.write(bytes(rng.getrandbits(8) for _ in range(chunk)))
        remaining -= chunk

if __name__ == "__main__":
    raise SystemExit(main())
