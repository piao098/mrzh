@echo off
setlocal
pushd "%~dp0"
set PYTHONUTF8=1
".venv\Scripts\python.exe" -m python_test.skull_pair %*
set "status=%errorlevel%"
popd
if "%~1"=="" pause
exit /b %status%
