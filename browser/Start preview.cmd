@echo off
setlocal
cd /d "%~dp0"
set "HUB_MODE=local"
set "PORT=4387"
if not defined HUB_LOCAL_DIR set "HUB_LOCAL_DIR=%LOCALAPPDATA%\COD-Zombies-Recompiled\hub-preview"
powershell.exe -Command "try { if ((Invoke-RestMethod -Uri 'http://127.0.0.1:4387/api/board?compact=1' -TimeoutSec 3).local) { exit 0 } } catch {} exit 1"
if errorlevel 1 (
  start "Community Hub" /min node server.mjs
  timeout /t 4 /nobreak >nul
)
start "" http://127.0.0.1:4387/
endlocal
