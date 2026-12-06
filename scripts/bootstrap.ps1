$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$venv = Join-Path $root '.venv'
if (-not (Test-Path -LiteralPath $venv)) { python -m venv $venv }
$python = Join-Path $venv 'Scripts\python.exe'
& $python -m pip install --upgrade pip
& $python -m pip install -r (Join-Path $root 'requirements.txt')
$dependencyRoot = Join-Path $root '.deps'
New-Item -ItemType Directory -Force -Path $dependencyRoot | Out-Null
$version = '1.32.0'
$package = Join-Path $dependencyRoot "onnxruntime-gpu.windows.$version.nupkg"
$destination = Join-Path $dependencyRoot "onnxruntime-gpu-windows-$version"
if (-not (Test-Path -LiteralPath $package)) {
    $uri = "https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime.gpu.windows/$version/microsoft.ml.onnxruntime.gpu.windows.$version.nupkg"
    Invoke-WebRequest -Uri $uri -OutFile $package
}
if (-not (Test-Path -LiteralPath $destination)) { Expand-Archive -LiteralPath $package -DestinationPath $destination }
Write-Output "Bootstrap complete: $root"
