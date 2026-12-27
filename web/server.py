#!/usr/bin/env python3
"""Local web dashboard bridge for the PAQ6-Next streaming CLI."""
from __future__ import annotations
import argparse, json, os, re, shutil, sqlite3, subprocess, sys, tempfile, threading, time, uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse, parse_qs, quote

ROOT = Path(sys.executable).resolve().parent if getattr(sys, "frozen", False) else Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
DATA = Path(os.environ.get("PAQ6NEXT_DATA_DIR", str(ROOT / "web-data"))).expanduser().resolve()
ARCHIVES = DATA / "archives"
DB = DATA / "dashboard.sqlite3"
MAX_UPLOAD = int(os.environ.get("PAQ6NEXT_MAX_UPLOAD", str(8 * 1024**3)))
JOBS = {}
JOB_LOCK = threading.RLock()
def find_exe():
    candidates = ([ROOT / "build" / "Release" / "paq6next.exe", ROOT / "build" / "paq6next.exe",
                   ROOT / "build" / "paq6next"] if os.name == "nt" else
                  [ROOT / "build" / "paq6next", ROOT / "build" / "Release" / "paq6next"])
    configured = os.environ.get("PAQ6NEXT_EXE")
    if configured: candidates.insert(0, Path(configured).expanduser().resolve())
    return next((p for p in candidates if p.is_file()), None)
def connect_db():
    DATA.mkdir(parents=True, exist_ok=True)
    ARCHIVES.mkdir(parents=True, exist_ok=True)
    db = sqlite3.connect(DB)
    db.row_factory = sqlite3.Row
    db.execute("CREATE TABLE IF NOT EXISTS history (id TEXT PRIMARY KEY, operation TEXT NOT NULL, input_name TEXT NOT NULL, output_name TEXT NOT NULL, status TEXT NOT NULL, input_size INTEGER NOT NULL, output_size INTEGER NOT NULL, duration_ms INTEGER NOT NULL, created_at TEXT NOT NULL, details TEXT NOT NULL DEFAULT '')")
    db.execute("CREATE TABLE IF NOT EXISTS archives (id TEXT PRIMARY KEY, name TEXT NOT NULL, disk_name TEXT NOT NULL, size INTEGER NOT NULL, created_at TEXT NOT NULL)")
    db.commit()
    return db
def log_operation(operation, input_name, output_name, status, input_size, output_size, duration_ms, details=''):
    db=connect_db()
    db.execute("INSERT INTO history VALUES (?,?,?,?,?,?,?,?,?,?)", (uuid.uuid4().hex,operation,input_name,output_name,status,input_size,output_size,duration_ms,time.strftime('%Y-%m-%d %H:%M:%S'),details[:2000]))
    db.commit(); db.close()
def parse_progress_line(line):
    parts = line.strip().split()
    if len(parts) != 3 or parts[0] != "P6PROGRESS":
        return None
    try:
        done, total = int(parts[1]), int(parts[2])
    except ValueError:
        return None
    if done < 0 or total < 0 or (total and done > total):
        return None
    return done, total
def safe_name(raw, fallback):
    name = Path(raw or fallback).name
    name = re.sub(r"[^\w.() -]+", "_", name, flags=re.UNICODE).strip(" .")
    return (name or fallback)[:180]
def _sample_entropy(sample):
    if not sample:
        return 0.0
    counts = [0] * 256
    for value in sample:
        counts[value] += 1
    import math
    length = len(sample)
    return -sum((n / length) * math.log2(n / length) for n in counts if n)


def _looks_precompressed(prefix, suffix):
    signatures = (
        b"PK\\x03\\x04", b"7z\\xbc\\xaf\\x27\\x1c", b"Rar!\\x1a\\x07",
        b"\\x1f\\x8b", b"BZh", b"\\xfd7zXZ\\x00", b"\\x28\\xb5\\x2f\\xfd",
        b"\\x04\\x22\\x4d\\x18", b"PAR1", b"SQLite format 3\\x00",
        b"\\x89PNG\\r\\n\\x1a\\n", b"GIF87a", b"GIF89a", b"\\xff\\xd8\\xff",
        b"RIFF"
    )
    if any(prefix.startswith(sig) for sig in signatures):
        return True
    # Extensions are a secondary hint only; unknown extensions are classified by content.
    return suffix in {
        ".7z", ".zip", ".rar", ".gz", ".bz2", ".xz", ".zst", ".lz4",
        ".jpg", ".jpeg", ".png", ".webp", ".gif", ".mp3", ".mp4",
        ".mkv", ".avi", ".pdf", ".docx", ".xlsx", ".pptx"
    }


def choose_internal_codec(source, source_name):
    """Classify by size, signatures and entropy sampled across the file, not just its name."""
    size = source.stat().st_size
    if size == 0:
        return "paq"
    # PAQ's streaming encoder is the safe path for large inputs; LZMA2 currently
    # materializes its input and is deliberately capped below this threshold.
    if size > 256 * 1024 * 1024:
        return "paq"
    suffix = Path(source_name).suffix.lower()
    with source.open("rb") as stream:
        prefix = stream.read(64)
        if _looks_precompressed(prefix, suffix):
            return "lzma2"
        # Probe up to five evenly distributed windows. This catches files whose
        # beginning is atypical (headers, metadata, or a low-entropy preamble).
        window = min(256 * 1024, size)
        offsets = sorted({0, max(0, (size - window) // 4),
                          max(0, (size - window) // 2),
                          max(0, 3 * (size - window) // 4), max(0, size - window)})
        entropies = []
        for offset in offsets:
            stream.seek(offset)
            sample = stream.read(window)
            if sample:
                entropies.append(_sample_entropy(sample))
    if not entropies:
        return "paq"
    mean_entropy = sum(entropies) / len(entropies)
    # Use a conservative high-entropy boundary; ambiguous/structured data stays on PAQ.
    if mean_entropy >= 7.72 and min(entropies) >= 7.45:
        return "lzma2"
    return "paq"


def run_job(job_id, exe, operation, source, output, source_name, output_name, archive_id, max_output_size, codec='paq'):
    started = time.perf_counter()
    command = ([str(exe), "c", str(source), str(output), "--codec", codec] if codec != "paq" else [str(exe), "c", str(source), str(output)]) if operation == "compress" else [str(exe), "d", str(source), str(output), str(max_output_size)]
    with JOB_LOCK:
        if not JOBS[job_id]["cancel_requested"]:
            JOBS[job_id]["status"] = "running"
    try:
        process = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                                   text=True, encoding="utf-8", errors="replace", bufsize=1)
        with JOB_LOCK:
            JOBS[job_id]["process"] = process
            if JOBS[job_id]["cancel_requested"]:
                try:
                    process.terminate()
                except OSError:
                    pass
        messages = []
        assert process.stderr is not None
        for line in process.stderr:
            line = line.strip()
            parsed_progress = parse_progress_line(line)
            if parsed_progress is not None:
                done, total = parsed_progress
                with JOB_LOCK:
                    job = JOBS[job_id]
                    job["processed_bytes"] = done
                    if total:
                        job["total_bytes"] = total
                    job["progress"] = min(100.0, done * 100.0 / total) if total else 0.0
            elif line:
                messages.append(line)
        return_code = process.wait()
        elapsed = int((time.perf_counter() - started) * 1000)
        with JOB_LOCK:
            job = JOBS[job_id]
            cancelled = job["cancel_requested"]
        if cancelled:
            output.unlink(missing_ok=True)
            Path(str(output) + ".paq6next.tmp").unlink(missing_ok=True)
            log_operation(operation, source_name, output_name, "cancelled", source.stat().st_size, 0, elapsed, "Cancelled by user")
            with JOB_LOCK:
                job.update(status="cancelled", error="عملیات به درخواست کاربر لغو شد.", progress=0.0)
        elif return_code != 0:
            output.unlink(missing_ok=True)
            Path(str(output) + ".paq6next.tmp").unlink(missing_ok=True)
            message = "\\n".join(messages)[-3000:] or f"فرایند با کد {return_code} متوقف شد."
            log_operation(operation, source_name, output_name, "failed", source.stat().st_size, 0, elapsed, message)
            with JOB_LOCK:
                job.update(status="failed", error=message)
        else:
            input_size = source.stat().st_size
            output_size = output.stat().st_size
            if operation == "compress":
                db = connect_db()
                db.execute("INSERT INTO archives VALUES (?,?,?,?,?)", (archive_id, output_name, output.name, output_size, time.strftime("%Y-%m-%d %H:%M:%S")))
                db.commit()
                db.close()
            log_operation(operation, source_name, output_name, "success", input_size, output_size, elapsed)
            # Keep the uploaded source intact; compression must never delete user data.
            with JOB_LOCK:
                job.update(status="completed", progress=100.0, processed_bytes=job["total_bytes"], output_size=output_size,
                           input_size=input_size, duration_ms=elapsed,
                           compression_percent=((input_size-output_size)*100.0/input_size if input_size else 0.0),
                           codec=codec if operation == "compress" else "auto-detect")
    except Exception as exc:
        output.unlink(missing_ok=True)
        Path(str(output) + ".paq6next.tmp").unlink(missing_ok=True)
        with JOB_LOCK:
            JOBS[job_id].update(status="failed", error=str(exc))
        try:
            log_operation(operation, source_name, output_name, "failed", source.stat().st_size if source.exists() else 0, 0,
                          int((time.perf_counter() - started) * 1000), str(exc))
        except Exception:
            pass
    finally:
        with JOB_LOCK:
            JOBS[job_id]["process"] = None
            JOBS[job_id]["finished_at"] = time.time()

class Handler(BaseHTTPRequestHandler):
    server_version = "PAQ6NextDashboard/1.0"
    def log_message(self, fmt, *args): print("[dashboard] " + (fmt % args))
    def send_json(self, code, payload):
        data = json.dumps(payload, ensure_ascii=False).encode()
        self.send_response(code); self.send_header("Content-Type","application/json; charset=utf-8")
        self.send_header("Content-Length",str(len(data))); self.send_header("Cache-Control","no-store")
        self.end_headers(); self.wfile.write(data)
    def do_GET(self):
        path = urlparse(self.path).path
        if path in ("/","/index.html"):
            data=(WEB/"dashboard.html").read_bytes()
            self.send_response(200); self.send_header("Content-Type","text/html; charset=utf-8")
            self.send_header("Content-Length",str(len(data))); self.end_headers(); self.wfile.write(data); return
        if path == "/api/history":
            db=connect_db(); rows=[dict(r) for r in db.execute("SELECT * FROM history ORDER BY rowid DESC LIMIT 200")]; db.close()
            return self.send_json(200,{"items":rows})
        if path == "/api/archives":
            db=connect_db(); rows=[dict(r) for r in db.execute("SELECT id,name,size,created_at FROM archives ORDER BY rowid DESC")]; db.close()
            return self.send_json(200,{"items":rows})
        if path.startswith("/api/archives/") and path.endswith("/download"):
            archive_id=path.split("/")[-2]; db=connect_db(); row=db.execute("SELECT * FROM archives WHERE id=?",(archive_id,)).fetchone(); db.close()
            if not row: return self.send_json(404,{"error":"آرشیو پیدا نشد."})
            target=ARCHIVES/row["disk_name"]
            if not target.is_file(): return self.send_json(404,{"error":"فایل آرشیو روی دیسک پیدا نشد."})
            return self.send_file(target,row["name"])
        if path.startswith("/api/jobs/"):
            parts = path.strip("/").split("/")
            if len(parts) not in (3, 4):
                return self.send_json(404, {"error": "شناسه عملیات نامعتبر است."})
            job_id = parts[2]
            with JOB_LOCK:
                job = JOBS.get(job_id)
                if not job:
                    return self.send_json(404, {"error": "عملیات پیدا نشد."})
                if len(parts) == 4 and parts[3] == "download":
                    if job["status"] != "completed":
                        return self.send_json(409, {"error": "خروجی هنوز آماده نیست."})
                    target = job["output"]
                    filename = job["output_name"]
                elif len(parts) == 3:
                    return self.send_json(200, {k: job[k] for k in ("id", "operation", "status", "progress", "processed_bytes", "total_bytes", "output_name", "output_size", "error", "codec", "input_size", "duration_ms", "compression_percent")})
                else:
                    return self.send_json(404, {"error": "مسیر عملیات پیدا نشد."})
            if not target.is_file():
                return self.send_json(404, {"error": "فایل خروجی پیدا نشد."})
            return self.send_file(target, filename)
        if path == "/api/status":
            exe=find_exe()
            if not exe: return self.send_json(503,{"error":"فایل اجرایی پیدا نشد. ابتدا پروژه را با CMake بسازید."})
            p=subprocess.run([str(exe),"--version"],capture_output=True,text=True,timeout=10)
            return self.send_json(200 if p.returncode==0 else 500,{"version":p.stdout.strip() or "unknown","executable":exe.name})
        self.send_error(404)
    def read_upload(self, target):
        length=int(self.headers.get("Content-Length","-1"))
        if length < 0: raise ValueError("طول فایل ارسالی مشخص نیست.")
        if length > MAX_UPLOAD: raise ValueError(f"حجم فایل از سقف مجاز ({MAX_UPLOAD} بایت) بیشتر است.")
        remaining=length
        with target.open("wb") as out:
            while remaining:
                chunk=self.rfile.read(min(1024*1024,remaining))
                if not chunk: raise ValueError("ارسال فایل ناقص است.")
                out.write(chunk); remaining-=len(chunk)
    def send_file(self, path, filename):
        size=path.stat().st_size
        self.send_response(200); self.send_header("Content-Type","application/octet-stream")
        self.send_header("Content-Length",str(size))
        self.send_header("Content-Disposition", "attachment; filename*=UTF-8''"+quote(filename))
        self.send_header("X-Output-Filename", quote(filename))
        self.send_header("Cache-Control","no-store"); self.end_headers()
        with path.open("rb") as f:
            while chunk:=f.read(1024*1024): self.wfile.write(chunk)
    def do_POST(self):
        parsed=urlparse(self.path); params=parse_qs(parsed.query)
        exe=find_exe()
        try:
            if parsed.path in ("/api/compress", "/api/extract"):
                if not exe:
                    raise RuntimeError("فایل اجرایی PAQ6-Next پیدا نشد.")
                raw = params.get("filename", ["input.bin"])[0]
                source_name = safe_name(raw, "input.bin")
                operation = "compress" if parsed.path.endswith("compress") else "extract"
                limit = params.get("max_output_bytes", ["1073741824"])[0]
                if not limit.isdigit() or int(limit) > 2**64 - 1:
                    raise ValueError("سقف استخراج نامعتبر است.")
                job_id = uuid.uuid4().hex
                job_dir = DATA / "jobs" / job_id
                job_dir.mkdir(parents=True, exist_ok=False)
                source = job_dir / source_name
                self.read_upload(source)
                # Select the internal engine automatically after upload.
                # Large inputs stay on PAQ's streaming path; bounded smaller inputs
                # may use the integrated LZMA2 encoder based on extension and entropy.
                codec = choose_internal_codec(source, source_name) if operation == "compress" else "paq"
                archive_id = uuid.uuid4().hex if operation == "compress" else ""
                if operation == "compress":
                    output_name = source_name + ".p6nx"
                    ARCHIVES.mkdir(parents=True, exist_ok=True)
                    output = ARCHIVES / (archive_id + "_" + output_name)
                else:
                    output_name = source_name[:-5] if source_name.lower().endswith(".p6nx") else source_name + ".restored"
                    output = job_dir / output_name
                with JOB_LOCK:
                    JOBS[job_id] = {"id": job_id, "operation": operation, "status": "queued",
                        "progress": 0.0, "processed_bytes": 0, "total_bytes": source.stat().st_size if operation == "compress" else 0,
                        "output_name": output_name, "output_size": 0, "error": "", "source": source,
                        "codec": codec if operation == "compress" else "auto-detect",
                        "input_size": source.stat().st_size, "duration_ms": 0, "compression_percent": 0.0,
                        "output": output, "process": None, "cancel_requested": False}
                thread = threading.Thread(target=run_job, args=(job_id, exe, operation, source, output,
                    source_name, output_name, archive_id, limit, codec), daemon=True)
                thread.start()
                return self.send_json(202, {"job_id": job_id, "status": "queued"})
            if parsed.path.startswith("/api/jobs/") and parsed.path.endswith("/cancel"):
                job_id = parsed.path.strip("/").split("/")[-2]
                with JOB_LOCK:
                    job = JOBS.get(job_id)
                    if not job:
                        return self.send_json(404, {"error": "عملیات پیدا نشد."})
                    if job["status"] in ("completed", "failed", "cancelled"):
                        return self.send_json(409, {"error": "این عملیات قبلاً پایان یافته است."})
                    job["cancel_requested"] = True
                    process = job.get("process")
                    if process is not None and process.poll() is None:
                        try:
                            process.terminate()
                        except OSError:
                            pass
                    job["status"] = "cancelling"
                return self.send_json(200, {"ok": True, "status": "cancelling"})
            if parsed.path == "/api/archives/delete":
                length=int(self.headers.get("Content-Length","0"))
                if length>2048: raise ValueError("درخواست نامعتبر است.")
                body=json.loads(self.rfile.read(length) or b"{}"); archive_id=str(body.get("id",""))
                db=connect_db(); row=db.execute("SELECT * FROM archives WHERE id=?",(archive_id,)).fetchone()
                if not row: db.close(); return self.send_json(404,{"error":"آرشیو پیدا نشد."})
                (ARCHIVES/row["disk_name"]).unlink(missing_ok=True); db.execute("DELETE FROM archives WHERE id=?",(archive_id,)); db.commit(); db.close()
                return self.send_json(200,{"ok":True})
            if parsed.path == "/api/benchmark":
                if not exe: raise RuntimeError("فایل اجرایی PAQ6-Next پیدا نشد.")
                length=int(self.headers.get("Content-Length","0"))
                if length>4096: raise ValueError("درخواست بیش از حد بزرگ است.")
                body=json.loads(self.rfile.read(length) or b"{}")
                size=float(body.get("size_mib",1))
                if not 0.03125 <= size <= 64: raise ValueError("حجم آزمون باید بین 0.03125 و 64 MiB باشد.")
                with tempfile.TemporaryDirectory(prefix="paq6next-bench-") as td:
                    out=Path(td)/"results"
                    script=ROOT/"benchmarks"/"benchmark_suite.py"
                    run=subprocess.run([sys.executable,str(script),"--exe",str(exe),
                                        "--size-mib",str(size),"--output-dir",str(out)],
                                       cwd=ROOT,capture_output=True,text=True,timeout=24*60*60)
                    if run.returncode: raise RuntimeError((run.stderr or run.stdout or "Benchmark ناموفق بود").strip()[-3000:])
                    report=(out/"report.md").read_text(encoding="utf-8")
                    summary=json.loads((out/"summary.json").read_text(encoding="utf-8"))
                    return self.send_json(200,{"report":report,"summary":summary})
            self.send_error(404)
        except (ValueError, json.JSONDecodeError) as e: self.send_json(400,{"error":str(e)})
        except subprocess.TimeoutExpired: self.send_json(504,{"error":"زمان مجاز اجرای عملیات به پایان رسید."})
        except Exception as e: self.send_json(500,{"error":str(e)})
def main():
    parser=argparse.ArgumentParser(description="PAQ6-Next local web dashboard")
    parser.add_argument("--host",default="127.0.0.1",help="Bind address; default is localhost only")
    parser.add_argument("--port",type=int,default=8765)
    args=parser.parse_args()
    if args.host not in ("127.0.0.1","localhost","::1") and os.environ.get("PAQ6NEXT_ALLOW_REMOTE")!="1":
        parser.error("Remote binding is disabled. Set PAQ6NEXT_ALLOW_REMOTE=1 only on a trusted network.")
    if not find_exe(): print("WARNING: Build the C++ executable first (cmake --build build --config Release).")
    print(f"PAQ6-Next dashboard: http://{args.host}:{args.port}")
    ThreadingHTTPServer((args.host,args.port),Handler).serve_forever()
if __name__=="__main__": main()
