param([switch]$Replay, [string]$ReportVersion = 'V7_6_38')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
New-Item -ItemType Directory -Force build/review, logs/build | Out-Null
$compiler = 'C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/bin/clang-cl.exe'
$checks = @('combat_hardening_compile', 'combat_angles', 'combat_delivery', 'boost_combat_policy', 'prediction_timing', 'anti_aim_patterns', 'defense_history', 'pose_break', 'weapon_aim_policy', 'source_animation_model', 'anti_aim_desync', 'hud_layout', 'esp_layout', 'resolver_pose_evidence', 'shift_controller', 'combat_inference', 'frame_work', 'defense_game', 'shot_yield', 'arrival_calibration', 'arrival_kernel', 'precision_tap', 'forecast_resolver', 'forecast_poses')
$report = @()
foreach ($testName in $checks) {
    $arguments = @('/nologo', '/std:c++latest', '/O2', '/fp:fast', '/EHsc', '/W3', '/WX', '-Wno-nan-infinity-disabled', '--target=i686-pc-windows-msvc', "tests/$testName.cpp", "/Fobuild/review/$testName.obj")
    if ($testName -eq 'combat_hardening_compile') { $arguments += '/c' }
    else { $arguments += "/Febuild/review/$testName.exe" }
    & $compiler @arguments
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed for $testName" }
    if ($testName -ne 'combat_hardening_compile') {
        & "./build/review/$testName.exe"
        if ($LASTEXITCODE -ne 0) { throw "Runtime check failed for $testName" }
    }
    $report += "PASS $testName (Win32, /O2 /fp:fast /W3 /WX)"
    Write-Output $report[-1]
}
python -m unittest discover -s tests -p 'test_*.py' -v
if ($LASTEXITCODE -ne 0) { throw 'Python regression checks failed' }
$report += 'PASS Python unittest discovery (all test_*.py)'
$report | Set-Content "logs/build/${ReportVersion}_CHECKS.log"

if ($Replay) {
    python tests/combat_v25_replay.py --output "logs/build/${ReportVersion}_REPLAY.json"
    if ($LASTEXITCODE -ne 0) { throw 'Historical audit failed' }
}
