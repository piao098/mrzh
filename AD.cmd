@echo off
setlocal
cd /d "%~dp0"
if not exist "build\strafe.exe" (
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "scripts\build_cpp.ps1"
    if errorlevel 1 goto end
)
".venv\Scripts\python.exe" scripts\strafe.py
:end
pause
