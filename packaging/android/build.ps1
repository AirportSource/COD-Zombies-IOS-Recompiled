param([Parameter(Mandatory)][string]$Workspace,[Parameter(Mandatory)][string]$Build,[Parameter(Mandatory)][string]$Output)
$ErrorActionPreference='Stop'
$pw=Get-Content -LiteralPath "$HOME/.android/codzrecompiled/key.dpapi" | ConvertTo-SecureString
$env:ZED_LOCAL_PASS=[Net.NetworkCredential]::new('',$pw).Password
try {
    python "$PSScriptRoot/build.py" $Workspace $Build $Output
    if($LASTEXITCODE){throw 'Android packaging failed'}
} finally {
    Remove-Item Env:\ZED_LOCAL_PASS
}
