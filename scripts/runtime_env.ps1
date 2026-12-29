$root = Split-Path -Parent $PSScriptRoot
$venv = Join-Path $root '.venv'
$site = & (Join-Path $venv 'Scripts\python.exe') -c "import sysconfig; print(sysconfig.get_paths()['purelib'])"
$paths = @(
    (& (Join-Path $venv 'Scripts\python.exe') -c "import sys; print(sys.base_prefix)"),
    'C:\Program Files\NVIDIA GPU Computing Toolkit\CUDA\v13.0\bin',
    (Join-Path $site 'nvidia\cudnn\bin'),
    (Join-Path $site 'nvidia\cu13\bin\x86_64'),
    (Join-Path $root '.deps\onnxruntime-gpu-windows-1.32.0\runtimes\win-x64\native'),
    (Join-Path $root 'build')
) | Where-Object { Test-Path -LiteralPath $_ }
$env:Path = ($paths -join ';') + ';' + $env:Path
