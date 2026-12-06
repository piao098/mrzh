$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'runtime_env.ps1')
$executable = Join-Path $root 'build\mrzh_live.exe'
if (-not (Test-Path -LiteralPath $executable)) { & (Join-Path $PSScriptRoot 'build_cpp.ps1') }
Push-Location $root
try { & $executable --config (Join-Path $root 'configs\default.ini') @args } finally { Pop-Location }
