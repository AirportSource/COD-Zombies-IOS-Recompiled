# Run in PowerShell on the local conversion workstation. Keep the source games local.
param([switch]$AllTests)
$ErrorActionPreference='Stop'
Push-Location (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..'))
$previousPath=$env:PYTHONPATH
try {
    $env:PYTHONPATH='dade;sdk/tools/bozkit;.;ios135/addon;ios135;ios135/arsenal9'
    function Invoke-ArsenalStage {
        param([string]$Script, [Parameter(ValueFromRemainingArguments=$true)][string[]]$Options)
        & '.\py315\Scripts\python.exe' -B (Join-Path $PSScriptRoot $Script) @Options
        if ($LASTEXITCODE -ne 0) {throw "Stage failed ($Script)"}
    }
    Invoke-ArsenalStage catalog.py
    Invoke-ArsenalStage convert_all.py
    Invoke-ArsenalStage pack.py
    Invoke-ArsenalStage config.py
    Invoke-ArsenalStage audio_bank.py
    Invoke-ArsenalStage calibrate.py
    if ($AllTests) {
        Invoke-ArsenalStage batch.py keysB build
        Invoke-ArsenalStage profile_tests.py
        Invoke-ArsenalStage audio_tests.py
        Invoke-ArsenalStage pair.py ui4 3000 33 47 15 25
        Invoke-ArsenalStage pair.py uiExit 2600 22 15
        Invoke-ArsenalStage batch.py stride
        Invoke-ArsenalStage batch.py reload
        Invoke-ArsenalStage runner.py lab run probeEPC 530 800x450 36
        Invoke-ArsenalStage runner.py lab run wave3500e55 3700 640x360 55
        Invoke-ArsenalStage runner.py lab run wave3850e20 4050 640x360 20
        Invoke-ArsenalStage runner.py lab run extended 1120 640x360 29
        Invoke-ArsenalStage runner.py lab run checkHD 240 1280x720 22
        Invoke-ArsenalStage runner.py lab run checkWide 240 1280x540 22
        Invoke-ArsenalStage batch.py box
        Invoke-ArsenalStage runner.py lab run pap2 1055
        Invoke-ArsenalStage runner.py lab run modeHud 1390 800x450 47
        Invoke-ArsenalStage runner.py lab run modeMaster 1380 800x450 33
        Invoke-ArsenalStage runner.py lab run swapM16 1450 640x360 47
        Invoke-ArsenalStage runner.py lab run swapAUG 1450 640x360 33
        Invoke-ArsenalStage runner.py lab run papM16 1060 800x450 1
        Invoke-ArsenalStage runner.py lab run papAUG 1060 800x450 4
        Invoke-ArsenalStage runner.py lab run papChina 1060 800x450 18
        foreach($id in 18,30,46){
            Invoke-ArsenalStage runner.py lab run "reloadV3$id" 995 640x360 $id
        }
        foreach($id in 18,30,46,47){
            Invoke-ArsenalStage runner.py lab run "wave3900e$id" 4110 640x360 $id
            Invoke-ArsenalStage runner.py lab run "wave3900HPmatch$id" 4020 480x270 $id
        }
    }
    Invoke-ArsenalStage runner.py build run final 370
    Invoke-ArsenalStage check_browser.py
    if ($AllTests) {
        Invoke-ArsenalStage pair.py finalPair 2300 -1 -1
        Invoke-ArsenalStage verify.py final
        Invoke-ArsenalStage publish_local.py
        Invoke-ArsenalStage check_audio.py
        Invoke-ArsenalStage check_profiles.py
        Invoke-ArsenalStage cycle_tests.py run
        Invoke-ArsenalStage check_coop.py
        $qa=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..\..\outputs\Arsenal-One-Window-9\Lab.exe'))
        if (Test-Path -LiteralPath $qa -PathType Leaf) {Remove-Item -LiteralPath $qa}
    }
} finally {
    $env:PYTHONPATH=$previousPath
    Pop-Location
}
