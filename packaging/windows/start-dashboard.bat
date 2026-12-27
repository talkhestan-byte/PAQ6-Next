@echo off
setlocal
cd /d "%~dp0"
set "PAQ6NEXT_EXE=%~dp0paq6next.exe"
if not exist "%PAQ6NEXT_EXE%" (
  echo PAQ6-Next engine was not found beside this launcher.
  pause
  exit /b 1
)
where py >nul 2>nul
if %errorlevel%==0 (
  set "PYTHON=py -3"
) else (
  where python >nul 2>nul
  if errorlevel 1 (
    echo Python 3 is required. Install Python 3 and enable "Add Python to PATH".
    pause
    exit /b 1
  )
  set "PYTHON=python"
)
echo Starting PAQ6-Next dashboard at http://127.0.0.1:8765
start "" http://127.0.0.1:8765
%PYTHON% web\server.py --host 127.0.0.1 --port 8765
if errorlevel 1 (
  echo Dashboard stopped with an error.
  pause
)
endlocal
