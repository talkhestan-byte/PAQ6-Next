import importlib.util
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
    def test_dashboard_exists(self):
        self.assertTrue((ROOT / "web" / "dashboard.html").is_file())
if __name__ == "__main__": unittest.main()
