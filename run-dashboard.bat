@echo off
setlocal
cd /d "%~dp0"
where py >nul 2>nul
if %errorlevel%==0 (
  start "" http://127.0.0.1:8765
  py -3 web\server.py
) else (
  start "" http://127.0.0.1:8765
  python web\server.py
)
