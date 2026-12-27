from __future__ import annotations
import os
import sys
import threading
import time
import webbrowser
from pathlib import Path

ROOT = Path(sys.executable).resolve().parent if getattr(sys, "frozen", False) else Path(__file__).resolve().parents[1]
os.environ["PAQ6NEXT_EXE"] = str(ROOT / "paq6next.exe")
os.environ.setdefault("PAQ6NEXT_DATA_DIR", str(Path(os.environ.get("LOCALAPPDATA", str(ROOT))) / "PAQ6-Next" / "Data"))

from server import main

def open_dashboard() -> None:
    time.sleep(1.5)
    webbrowser.open("http://127.0.0.1:8765")

if __name__ == "__main__":
    threading.Thread(target=open_dashboard, daemon=True).start()
    main()
