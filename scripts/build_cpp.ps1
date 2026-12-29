param([string]$BuildDirectory = 'build')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$vs = 'G:\Microsoft Visual Studio\18\BuildTools'
$devcmd = Join-Path $vs 'Common7\Tools\VsDevCmd.bat'
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$ninja = (Get-Command ninja -ErrorAction Stop).Source
if (-not (Test-Path -LiteralPath $devcmd)) { throw "Visual Studio environment missing: $devcmd" }
$build = Join-Path $root $BuildDirectory
$command = "set VSLANG=1033 && `"$devcmd`" -arch=x64 -host_arch=x64 >nul && `"$cmake`" -S `"$root`" -B `"$build`" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_MAKE_PROGRAM=`"$ninja`" && `"$cmake`" --build `"$build`" --config Release"
cmd.exe /d /s /c $command
if ($LASTEXITCODE -ne 0) { throw "C++ build failed: $LASTEXITCODE" }
