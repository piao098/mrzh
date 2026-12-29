param(
    [Parameter(Mandatory)] [ValidateSet('prepare','train')] [string]$Action,
    [Parameter(Mandatory)] [string]$Source,
    [Parameter(Mandatory)] [string]$Out,
    [string]$Confirmed,
    [int]$Epochs = 40,
    [int]$Size = 960,
    [int]$Batch = 4,
    [string]$Python = 'D:\python\python.exe',
    [string]$GpuRuntime = 'D:\mrzh_gpu'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$priorPath = $env:PYTHONPATH
$priorUtf8 = $env:PYTHONUTF8
Push-Location $root
try {
    $env:PYTHONUTF8 = '1'
    if ($Action -eq 'prepare') {
        & "$root\.venv\Scripts\python.exe" -m python_test.learn prepare $Source $Out
    } else {
        if (-not $Confirmed) { throw 'Missing -Confirmed path to confirmed.json' }
        $env:PYTHONPATH = "$root\.deps\skull;$GpuRuntime"
        & $Python -m python_test.learn train $Source $Confirmed $Out --epochs $Epochs --size $Size --batch $Batch
    }
    if ($LASTEXITCODE -ne 0) { throw "skull $Action failed: $LASTEXITCODE" }
} finally {
    $env:PYTHONPATH = $priorPath
    $env:PYTHONUTF8 = $priorUtf8
    Pop-Location
}
