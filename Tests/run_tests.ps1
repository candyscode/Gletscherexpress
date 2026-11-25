# Baut die Kern-Tests mit MSVC (ohne Unreal) und führt sie aus.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$core = Join-Path $root "Source\Gletscherexpress\SimCore"
$out = Join-Path $root "Intermediate\CoreTests"
New-Item -ItemType Directory -Force $out | Out-Null

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars64.bat"

$sources = @("$PSScriptRoot\CoreTests.cpp", "$core\FunicularSim.cpp", "$core\Faults.cpp") -join '" "'
$cmd = "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /EHsc /W4 /WX /permissive- /O2 /I`"$core`" `"$sources`" /Fo`"$out\\`" /Fe`"$out\CoreTests.exe`""
cmd /c $cmd
if ($LASTEXITCODE -ne 0) { throw "Kompilieren fehlgeschlagen" }
& "$out\CoreTests.exe"
exit $LASTEXITCODE
