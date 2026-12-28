param([switch]$TimerOnly)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ($TimerOnly) {
    & (Join-Path $PSScriptRoot 'build_cpp.ps1')
    & (Join-Path $root 'build\timer\timer_tests.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Q timer tests failed' }
    return
}
$python = Join-Path $root '.venv\Scripts\python.exe'
if (-not (Test-Path -LiteralPath $python)) { & (Join-Path $PSScriptRoot 'bootstrap.ps1') }
Push-Location $root
try {
    . (Join-Path $PSScriptRoot 'runtime_env.ps1')
    & $python -m unittest discover -s tests -v
    if ($LASTEXITCODE -ne 0) { throw 'Python unit tests failed' }
    & $python -m python_test.main --source screen --frames 2 --headless
    if ($LASTEXITCODE -ne 0) { throw 'Python inference smoke test failed' }
    & (Join-Path $PSScriptRoot 'build_cpp.ps1')
    & (Join-Path $root 'build\timer\timer_tests.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Q timer tests failed' }
    & (Join-Path $root 'build\mrzh_core_tests.exe')
    if ($LASTEXITCODE -ne 0) { throw 'C++ core tests failed' }
    & (Join-Path $PSScriptRoot 'run_cpp.ps1') --frames 2 --headless
    if ($LASTEXITCODE -ne 0) { throw 'C++ live smoke test failed' }
    & (Join-Path $PSScriptRoot 'run_cpp.ps1') --frames 2 --headless --test-capture-recovery
    if ($LASTEXITCODE -ne 0) { throw 'C++ DXGI recovery test failed' }
} finally { Pop-Location }
