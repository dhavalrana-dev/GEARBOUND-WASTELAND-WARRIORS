# Builds and runs the standalone Unreal core parity checks with MSVC, without the Unreal editor.
# Usage (from the repository root): powershell -File unreal/Tools/CoreParity/run_core_parity.ps1 [-Check]
param([switch]$Check)
$ErrorActionPreference = 'Stop'

$repo = Resolve-Path (Join-Path $PSScriptRoot '..\..\..')
$core = Join-Path $repo 'unreal\Source\GearboundCore'
$out = Join-Path $repo 'unreal\Intermediate\CoreParity'
New-Item -ItemType Directory -Force $out | Out-Null

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'No Visual Studio installation with the C++ x64 tools was found.' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'

$sources = @(Get-ChildItem (Join-Path $core 'Private') -Filter *.cpp | Where-Object { $_.Name -ne 'GearboundCoreModule.cpp' } | ForEach-Object { '"' + $_.FullName + '"' })
$sources += '"' + (Join-Path $PSScriptRoot 'CoreParityMain.cpp') + '"'
$exe = Join-Path $out 'CoreParity.exe'
$compile = "cl /nologo /std:c++20 /EHsc /W4 /WX /permissive- /O2 /utf-8 /I`"$core\Public`" /Fo`"$out\\`" /Fe`"$exe`" $($sources -join ' ')"
$env:PATH = (Split-Path $vswhere) + ";" + $env:PATH
cmd /c "`"$vcvars`" >nul && $compile"
if ($LASTEXITCODE -ne 0) { throw "Compiling the core parity runner failed ($LASTEXITCODE)." }

& $exe (Join-Path $repo 'shared')
exit $LASTEXITCODE
