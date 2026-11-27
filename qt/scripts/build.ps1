# Configure and build the Qt shell on Windows; optionally test or run it.
#   qt\scripts\build.ps1                build
#   qt\scripts\build.ps1 -Test          build and run both CTest tests
#   qt\scripts\build.ps1 -Run           build and start the shell
param(
    [switch]$Test,
    [switch]$Run,
    [string]$Qt,
    [Parameter(ValueFromRemainingArguments = $true)][string[]]$AppArguments
)
$ErrorActionPreference = 'Stop'
$source = Split-Path $PSScriptRoot -Parent
if (-not $Qt) { $Qt = Join-Path $source 'build\sdk\windows' }
if (-not (Test-Path (Join-Path $Qt 'lib\cmake\Qt6'))) {
    throw "No Qt in $Qt. Fetch it first: python qt\scripts\fetch_qt.py windows"
}

$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $cmake = & $vswhere -products * -find '**\CMake\bin\cmake.exe' | Select-Object -First 1
}
if (-not $cmake) { throw 'CMake was not found on PATH or inside Visual Studio.' }
$ctest = Join-Path (Split-Path $cmake -Parent) 'ctest.exe'

function Invoke-Step([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed with code $LASTEXITCODE" }
}

Push-Location $source
try {
    Invoke-Step $cmake @('--preset', 'windows', "-DCMAKE_PREFIX_PATH=$Qt")
    Invoke-Step $cmake @('--build', '--preset', 'windows', '--parallel')
    if ($Test) { Invoke-Step $ctest @('--preset', 'windows', '--verbose') }
    if ($Run) {
        $env:PATH = (Join-Path $Qt 'bin') + ';' + $env:PATH
        & (Join-Path $source 'build\windows\Release\VetroLookQtShell.exe') @AppArguments
    }
}
finally {
    Pop-Location
}
