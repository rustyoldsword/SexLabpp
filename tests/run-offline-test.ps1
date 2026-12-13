# Builds and runs one standalone offline test (no game, no CommonLib).
# Usage: pwsh -File tests\run-offline-test.ps1 <TestName>   (file tests\<TestName>.cpp)
param([Parameter(Mandatory)][string]$Name)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$vcvars = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
$out = Join-Path $root 'build\tests'
New-Item -ItemType Directory -Force $out | Out-Null
$src = Join-Path $root "tests\$Name.cpp"
$exe = Join-Path $out "$Name.exe"
$obj = Join-Path $out "$Name.obj"
& cmd /c "`"$vcvars`" >nul && cl /std:c++latest /EHsc /nologo /Fo`"$obj`" `"$src`" /Fe:`"$exe`""
if ($LASTEXITCODE -ne 0) { Write-Output "COMPILE FAILED: $Name"; exit 2 }
& $exe
exit $LASTEXITCODE
