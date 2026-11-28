# Builds and runs the offline regression tests in this folder (no game needed).
#
#   powershell -ExecutionPolicy Bypass -File tests\run_tests.ps1
#   powershell -ExecutionPolicy Bypass -File tests\run_tests.ps1 -Only defense_side,anti_aim_adaptive
#
# Each tests\*.cpp with a main() is compiled for Win32 with the release build's floating-point settings
# (clang-cl, /O2 /fp:fast /arch:SSE2; warnings are shown, not fatal) and executed; a non-zero exit code is a failure.
# Files without a main() are compile-time checks (static_assert) and are only compiled. test_*.py run through
# Python's unittest. Binaries go to build\tests\. Exit code: the number of failures.

param(
    [string[]]$Only = @()
)

$ErrorActionPreference = 'Stop'

$Tests = $PSScriptRoot
$Root = Split-Path $Tests -Parent
$Out = Join-Path $Root 'build\tests'
New-Item -ItemType Directory -Force $Out | Out-Null

$Clang = $null
$VsWhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (Test-Path $VsWhere) {
    $Vs = & $VsWhere -latest -products * -property installationPath
    if ($Vs) {
        $Candidate = Join-Path $Vs 'VC\Tools\Llvm\bin\clang-cl.exe'
        if (Test-Path $Candidate) { $Clang = $Candidate }
    }
}
if (-not $Clang) {
    $Command = Get-Command clang-cl -ErrorAction SilentlyContinue
    if ($Command) { $Clang = $Command.Source }
}
if (-not $Clang) { Write-Error 'clang-cl not found (install the Visual Studio "C++ Clang tools" component)' }

# Native tools write diagnostics to stderr; in Windows PowerShell that must not become a terminating error.
$ErrorActionPreference = 'Continue'

$Flags = @('--target=i686-pc-windows-msvc', '-fuse-ld=lld', '/nologo', '/std:c++latest', '/O2', '/fp:fast',
    '/arch:SSE2', '/EHsc', '/MD', '/W3', '/D_CRT_SECURE_NO_WARNINGS', '-Wno-multichar',
    '-Wno-nan-infinity-disabled',
    # The compile-time checks (static_assert over many seeds) need more than clang's default evaluation steps
    '/clang:-fconstexpr-steps=100000000')

$Failures = 0
$Results = @()

foreach ($Source in Get-ChildItem $Tests -Filter *.cpp | Sort-Object Name) {
    $Name = $Source.BaseName
    if ($Only.Count -and $Only -notcontains $Name) { continue }
    $Text = Get-Content $Source.FullName -Raw
    $Has_Main = $Text -match '\bint\s+main\s*\('
    $Exe = Join-Path $Out "$Name.exe"
    if ($Has_Main) {
        $Build = & $Clang @Flags $Source.FullName "/Fe$Exe" "/Fo$Out\$Name.obj" 2>&1
    } else {
        $Build = & $Clang @Flags '/Zs' $Source.FullName 2>&1
    }
    if ($LASTEXITCODE -ne 0) {
        $Failures += 1
        $Results += "FAIL $Name (compile)"
        $Build | ForEach-Object { "    $_" } | Write-Host
        continue
    }
    $Warnings = @($Build | Where-Object { "$_" -match 'warning:' })
    if ($Warnings.Count) { $Warnings | ForEach-Object { "    $_" } | Write-Host }
    if (-not $Has_Main) {
        $Results += "PASS $Name (compile-time checks)"
        continue
    }
    $Run = & $Exe 2>&1
    $Code = $LASTEXITCODE
    if ($Code -ne 0) {
        $Failures += 1
        $Results += "FAIL $Name (exit $Code)"
        $Run | Select-Object -Last 15 | ForEach-Object { "    $_" } | Write-Host
    } else {
        $Results += "PASS $Name"
    }
}

if (-not $Only.Count -or $Only -contains 'python') {
    $Python = Get-Command python -ErrorAction SilentlyContinue
    if ($Python) {
        Push-Location $Tests
        try {
            $Run = & $Python.Source -B -m unittest discover -s . -p 'test_*.py' 2>&1
            $Code = $LASTEXITCODE
        } finally {
            Pop-Location
        }
        if ($Code -ne 0) {
            $Failures += 1
            $Results += 'FAIL python unittest'
            $Run | Select-Object -Last 15 | ForEach-Object { "    $_" } | Write-Host
        } else {
            $Results += 'PASS python unittest (test_*.py)'
        }
    } else {
        $Results += 'SKIP python unittest (python not found)'
    }
}

$Results | ForEach-Object { Write-Host $_ }
Write-Host ("{0} failed" -f $Failures)
exit $Failures
