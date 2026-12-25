import importlib.util
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("paq6next_dashboard", ROOT / "web" / "server.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
class DashboardServerTests(unittest.TestCase):
    def test_safe_filename_removes_directories(self):
        self.assertEqual(module.safe_name("../../secret.txt", "fallback"), "secret.txt")
    def test_safe_filename_fallback(self):
        self.assertEqual(module.safe_name("...", "fallback.bin"), "fallback.bin")
    def test_progress_event_parser(self):
        self.assertEqual(module.parse_progress_line("P6PROGRESS 65536 131072"), (65536, 131072))
        self.assertIsNone(module.parse_progress_line("P6PROGRESS invalid 100"))
        self.assertIsNone(module.parse_progress_line("P6PROGRESS 101 100"))
    def test_dashboard_exists(self):
        self.assertTrue((ROOT / "web" / "dashboard.html").is_file())
    def test_dashboard_batch_controls_exist(self):
        html = (ROOT / "web" / "dashboard.html").read_text(encoding="utf-8")
        self.assertIn("webkitdirectory", html)
        self.assertIn("multiple", html)
        self.assertIn("processBatch", html)
        self.assertIn("/api/jobs/", html)
        self.assertIn("cancelActive", html)
        self.assertIn("processed_bytes", html)
        self.assertIn("توقف صف", html)
        self.assertIn("P6PK", html)
        self.assertIn("مکث صف", html)
        self.assertIn("ادامه صف", html)
        self.assertIn("bundleToZip", html)
        self.assertIn("webkitRelativePath", html)
        self.assertIn("ZIP32", html) if "ZIP32" in html else self.assertIn("0xffffffff", html)
    @unittest.skipUnless(shutil.which("node"), "Node.js is not installed")
    def test_dashboard_javascript_syntax(self):
        html = (ROOT / "web" / "dashboard.html").read_text(encoding="utf-8")
        scripts = re.findall(r"<script>(.*?)</script>", html, flags=re.DOTALL)
        self.assertGreaterEqual(len(scripts), 2)
        script = "\n".join(scripts)
        with tempfile.NamedTemporaryFile(mode="w", suffix=".js", encoding="utf-8") as f:
            f.write(script)
            f.flush()
            subprocess.run(["node", "--check", f.name], check=True, capture_output=True, text=True)
    def test_history_is_persisted_in_sqlite(self):
        import tempfile
        with tempfile.TemporaryDirectory() as td:
            old_data, old_archives, old_db = module.DATA, module.ARCHIVES, module.DB
            try:
                module.DATA = Path(td) / "data"
                module.ARCHIVES = module.DATA / "archives"
                module.DB = module.DATA / "dashboard.sqlite3"
                module.log_operation("compress", "input.txt", "input.txt.p6nx", "success", 100, 40, 12)
                db = module.connect_db()
                row = db.execute("SELECT operation,input_name,output_size,status FROM history").fetchone()
                db.close()
                self.assertEqual(tuple(row), ("compress", "input.txt", 40, "success"))
            finally:
                module.DATA, module.ARCHIVES, module.DB = old_data, old_archives, old_db
if __name__ == "__main__": unittest.main()
