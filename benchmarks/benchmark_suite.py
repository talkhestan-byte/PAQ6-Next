#!/usr/bin/env python3
"""Reproducible, file-based PAQ6-Next benchmark suite (standard library only)."""
from __future__ import annotations
import argparse, csv, gzip, json, math, os, random, shutil, subprocess, sys, time, zipfile
from pathlib import Path

def make_datasets(root: Path, size: int):
    rng = random.Random(0x50364E58)
    patterns = {
        "plain-text": b"PAQ6-Next is an experimental predictive compressor. Structured text contains repeated words and patterns.\n",
        "csv": b"2026-12-25,Truck-07,Customer-014,125.50,Delivered,North Yard\n",
        "json": b'{"date":"2026-12-25","vehicle":"truck-07","customer":"customer-014","quantity":125.5,"status":"delivered"}\n',
        "xml-html": b'<?xml version="1.0"?><record><date>2026-12-25</date><vehicle>truck-07</vehicle><status>delivered</status></record>\n',
        "source-code": b"static constexpr unsigned int update(unsigned int p, bool bit) {\n  const unsigned int target = bit ? 65535u : 0u;\n  return p + ((target - p) >> 5u);\n}\n",
        "logs": b"2026-12-25T10:15:32Z INFO worker=07 status=completed bytes=16384 duration_ms=42\n",
        "numeric-records": b"000001,125.500,0.03125,65535,20261225,1\n",
    }
    datasets = []
    for name, pattern in patterns.items():
        path = root / (name + ".dat")
        path.write_bytes((pattern * (size // len(pattern) + 1))[:size])
        datasets.append((name, path))
    pixels = bytearray(size)
    for i in range(size):
        x = i % 768
        pixels[i] = ((x // 24) * 7 + (i // 768) % 31) & 255
    path = root / "raw-image-pixels.dat"
    path.write_bytes(pixels)
    datasets.append(("raw-image-pixels", path))
    for name in ("opaque-binary", "random-bytes"):
        path = root / (name + ".dat")
        path.write_bytes(bytes(rng.getrandbits(8) for _ in range(size)))
        datasets.append((name, path))
    return datasets

def timed(fn):
    start = time.perf_counter()
    fn()
    return (time.perf_counter() - start) * 1000.0

def p6nx_case(exe, source, work):
    packed, restored = work / "test.p6nx", work / "restored.bin"
    enc = timed(lambda: subprocess.run([str(exe), "c", str(source), str(packed)], check=True, stdout=subprocess.DEVNULL))
    dec = timed(lambda: subprocess.run([str(exe), "d", str(packed), str(restored), str(source.stat().st_size * 2 + 1048576)], check=True, stdout=subprocess.DEVNULL))
    if restored.read_bytes() != source.read_bytes():
        raise RuntimeError("P6NX round-trip mismatch: " + source.name)
    return packed.stat().st_size, enc, dec

def gzip_case(source, work):
    packed, restored = work / "test.gz", work / "restored.gz.bin"
    def encode():
        with source.open("rb") as src, packed.open("wb") as raw:
            with gzip.GzipFile(fileobj=raw, mode="wb", compresslevel=9, mtime=0) as dst:
                shutil.copyfileobj(src, dst)
    def decode():
        with gzip.open(packed, "rb") as src, restored.open("wb") as dst:
            shutil.copyfileobj(src, dst)
    enc, dec = timed(encode), timed(decode)
    if restored.read_bytes() != source.read_bytes():
        raise RuntimeError("GZIP round-trip mismatch: " + source.name)
    return packed.stat().st_size, enc, dec

def zip_case(source, work):
    packed, out_dir = work / "test.zip", work / "zip-out"
    out_dir.mkdir(exist_ok=True)
    def encode():
        with zipfile.ZipFile(packed, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
            zf.write(source, arcname=source.name)
    def decode():
        with zipfile.ZipFile(packed, "r") as zf:
            zf.extractall(out_dir)
    enc, dec = timed(encode), timed(decode)
    if (out_dir / source.name).read_bytes() != source.read_bytes():
        raise RuntimeError("ZIP round-trip mismatch: " + source.name)
    return packed.stat().st_size, enc, dec

def seven_zip_case(exe, source, work):
    packed, out_dir = work / "test.7z", work / "7z-out"
    out_dir.mkdir(exist_ok=True)
    enc = timed(lambda: subprocess.run([exe, "a", "-t7z", "-mx=9", "-bd", str(packed), source.name], check=True, cwd=source.parent, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
    dec = timed(lambda: subprocess.run([exe, "x", "-y", "-bd", "-o" + str(out_dir), str(packed)], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
    if (out_dir / source.name).read_bytes() != source.read_bytes():
        raise RuntimeError("7-Zip round-trip mismatch: " + source.name)
    return packed.stat().st_size, enc, dec


def winrar_case(exe, source, work):
    packed, out_dir = work / "test.rar", work / "rar-out"
    out_dir.mkdir(exist_ok=True)
    enc = timed(lambda: subprocess.run(
        [exe, "a", "-ma5", "-m5", "-ep1", "-idq", str(packed), source.name],
        check=True, cwd=source.parent, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
    dec = timed(lambda: subprocess.run(
        [exe, "x", "-o+", "-idq", str(packed), str(out_dir) + os.sep],
        check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
    restored = out_dir / source.name
    if not restored.is_file() or restored.read_bytes() != source.read_bytes():
        raise RuntimeError("WinRAR round-trip mismatch: " + source.name)
    return packed.stat().st_size, enc, dec

def find_winrar():
    candidates = [shutil.which("rar"), shutil.which("WinRAR")]
    if sys.platform == "win32":
        candidates += [
            str(Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "WinRAR" / "Rar.exe"),
            str(Path(os.environ.get("ProgramFiles(x86)", "C:/Program Files (x86)")) / "WinRAR" / "Rar.exe"),
        ]
    for candidate in candidates:
        if candidate and Path(candidate).is_file():
            return str(Path(candidate).resolve())
    return None

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True, help="Path to paq6next executable")
    parser.add_argument("--output-dir", default="benchmark-results")
    parser.add_argument("--size-mib", type=float, default=1.0, help="Size per synthetic dataset in MiB")
    args = parser.parse_args()
    exe = Path(args.exe).expanduser().resolve()
    if not exe.is_file():
        parser.error("PAQ6-Next executable not found: " + str(exe))
    if not math.isfinite(args.size_mib) or args.size_mib <= 0:
        parser.error("--size-mib must be a positive finite number")
    size = max(1, int(args.size_mib * 1024 * 1024))
    out = Path(args.output_dir).expanduser().resolve()
    data_dir = out / "datasets"
    out.mkdir(parents=True, exist_ok=True)
    data_dir.mkdir(parents=True, exist_ok=True)
    datasets = make_datasets(data_dir, size)
    seven_zip = shutil.which("7z") or shutil.which("7zz")
    winrar = find_winrar()
    rows = []
    for name, source in datasets:
        work = out / ("work-" + name)
        work.mkdir(exist_ok=True)
        methods = [
            ("PAQ6-Next", lambda: p6nx_case(exe, source, work)),
            ("ZIP-deflate-9", lambda: zip_case(source, work)),
            ("GZIP-9", lambda: gzip_case(source, work)),
        ]
        if seven_zip:
            methods.append(("7-Zip-9", lambda: seven_zip_case(seven_zip, source, work)))
        if winrar:
            methods.append(("WinRAR-RAR5-m5", lambda: winrar_case(winrar, source, work)))
        for method, run in methods:
            packed, enc_ms, dec_ms = run()
            original = source.stat().st_size
            rows.append({
                "dataset": name, "method": method, "input_bytes": original,
                "archive_bytes": packed,
                "saved_percent": round(100.0 * (1.0 - packed / original), 4),
                "encode_ms": round(enc_ms, 3), "decode_ms": round(dec_ms, 3),
                "encode_mib_s": round(original / 1048576 / (enc_ms / 1000), 3) if enc_ms else 0,
                "decode_mib_s": round(original / 1048576 / (dec_ms / 1000), 3) if dec_ms else 0,
                "roundtrip": "PASS",
            })
            print(f"{name:20s} {method:16s} {packed:10d} bytes  {100.0 * (1.0-packed/original):8.2f}% saved  enc {enc_ms:9.1f} ms  dec {dec_ms:9.1f} ms")
    csv_path = out / "results.csv"
    with csv_path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    summaries = []
    for method in dict.fromkeys(row["method"] for row in rows):
        group = [row for row in rows if row["method"] == method]
        total_input = sum(row["input_bytes"] for row in group)
        total_archive = sum(row["archive_bytes"] for row in group)
        summaries.append({
            "method": method, "dataset_count": len(group),
            "simple_average_saved_percent": round(sum(r["saved_percent"] for r in group) / len(group), 4),
            "weighted_saved_percent": round(100.0 * (1.0-total_archive/total_input), 4),
            "total_input_bytes": total_input, "total_archive_bytes": total_archive,
        })
    (out / "summary.json").write_text(json.dumps({
        "notice": "Synthetic deterministic corpus; not a representative real-world file distribution.",
        "dataset_size_bytes": size, "seven_zip_available": bool(seven_zip),
        "winrar_available": bool(winrar), "winrar_executable": winrar, "summary": summaries,
    }, indent=2), encoding="utf-8")
    lines = [
        "# PAQ6-Next benchmark report", "",
        f"- Synthetic dataset size: {size:,} bytes each",
        "- Every reported row passed byte-for-byte round-trip verification.",
        "- Synthetic results are not a representative real-world average.",
        f"- 7-Zip available: {'yes' if seven_zip else 'no (skipped)'}",
        f"- WinRAR RAR5 available: {'yes' if winrar else 'no (skipped)'}", "",
        "| Method | Datasets | Simple average saved | Weighted saved | Input bytes | Archive bytes |",
        "|---|---:|---:|---:|---:|---:|",
    ]
    for item in summaries:
        lines.append(f"| {item['method']} | {item['dataset_count']} | {item['simple_average_saved_percent']:.2f}% | {item['weighted_saved_percent']:.2f}% | {item['total_input_bytes']:,} | {item['total_archive_bytes']:,} |")
    lines += ["", "Detailed per-file measurements are in results.csv.",
              "Weighted savings use total archive bytes divided by total input bytes.",
              "Negative savings mean the compressor expanded the data.", ""]
    (out / "report.md").write_text("\n".join(lines), encoding="utf-8")
    print("\nReports written to:")
    print(csv_path)
    print(out / "summary.json")
    print(out / "report.md")
    return 0

if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, subprocess.CalledProcessError, RuntimeError) as error:
        print("Benchmark failed:", error, file=sys.stderr)
        raise SystemExit(1)
