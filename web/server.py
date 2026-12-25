#!/usr/bin/env python3
"""Local web dashboard bridge for the PAQ6-Next streaming CLI."""
from __future__ import annotations
import argparse, json, os, re, sqlite3, subprocess, sys, tempfile, time, uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse, parse_qs, quote

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
DATA = ROOT / "web-data"
ARCHIVES = DATA / "archives"
DB = DATA / "dashboard.sqlite3"
MAX_UPLOAD = int(os.environ.get("PAQ6NEXT_MAX_UPLOAD", str(8 * 1024**3)))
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
def safe_name(raw, fallback):
    name = Path(raw or fallback).name
    name = re.sub(r"[^\w.() -]+", "_", name, flags=re.UNICODE).strip(" .")
    return (name or fallback)[:180]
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
            if parsed.path in ("/api/compress","/api/extract"):
                if not exe: raise RuntimeError("فایل اجرایی PAQ6-Next پیدا نشد.")
                raw=params.get("filename",["input.bin"])[0]
                source_name=safe_name(raw,"input.bin")
                with tempfile.TemporaryDirectory(prefix="paq6next-") as td:
                    folder=Path(td); source=folder/source_name
                    self.read_upload(source)
                    started=time.perf_counter(); is_compress=parsed.path.endswith("compress")
                    if is_compress:
                        archive_id=uuid.uuid4().hex; output_name=source_name+".p6nx"
                        ARCHIVES.mkdir(parents=True,exist_ok=True); output=ARCHIVES/(archive_id+"_"+output_name)
                        cmd=[str(exe),"c",str(source),str(output)]
                    else:
                        output=folder/(source_name.removesuffix(".p6nx") or "restored.bin"); output_name=output.name
                        limit=params.get("max_output_bytes",["1073741824"])[0]
                        if not limit.isdigit() or int(limit)>2**64-1: raise ValueError("سقف استخراج نامعتبر است.")
                        cmd=[str(exe),"d",str(source),str(output),limit]
                    run=subprocess.run(cmd,capture_output=True,text=True,timeout=24*60*60)
                    elapsed=int((time.perf_counter()-started)*1000)
                    if run.returncode:
                        if is_compress: output.unlink(missing_ok=True)
                        log_operation("compress" if is_compress else "extract",source_name,output_name,"failed",source.stat().st_size,0,elapsed,run.stderr or run.stdout)
                        raise RuntimeError((run.stderr or run.stdout or "عملیات ناموفق بود").strip()[-3000:])
                    if is_compress:
                        db=connect_db(); db.execute("INSERT INTO archives VALUES (?,?,?,?,?)",(archive_id,output_name,output.name,output.stat().st_size,time.strftime("%Y-%m-%d %H:%M:%S"))); db.commit(); db.close()
                    log_operation("compress" if is_compress else "extract",source_name,output_name,"success",source.stat().st_size,output.stat().st_size,elapsed)
                    self.send_file(output,output_name)
                return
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
