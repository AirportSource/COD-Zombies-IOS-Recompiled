@echo off
setlocal
cd /d "%~dp0"
set "HUB_MODE=demo"
set "PORT=4388"
powershell.exe -Command "try { if ((Invoke-WebRequest -UseBasicParsing http://127.0.0.1:4388/api/board?compact=1 -TimeoutSec 3).StatusCode -eq 200) { exit 0 } } catch {} exit 1"
if errorlevel 1 (
  start "Community Hub" /min node server.mjs
  timeout /t 4 /nobreak >nul
)
start "" http://127.0.0.1:4388/
endlocal
