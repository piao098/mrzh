$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'runtime_env.ps1')
$buildDirectory = 'build_diag'
& (Join-Path $PSScriptRoot 'build_cpp.ps1') -BuildDirectory $buildDirectory
$executable = Join-Path $root "$buildDirectory\mrzh_live.exe"
Push-Location $root
try { & $executable --config (Join-Path $root 'configs\default.ini') @args } finally { Pop-Location }
