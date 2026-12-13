# Append the resulting public receipt to the GitHub release notes.
param([Parameter(Mandatory)][string]$Installer,[Parameter(Mandatory)][string]$Version)
$ErrorActionPreference='Stop'
if ($Version -notmatch '^\d+\.\d+\.\d+$') {throw 'Expected x.y.z'}
$item=Get-Item -LiteralPath $Installer
if ($item.Name -cne 'COD-Zombies-Recompiled-Windows-x64.exe' -or $item.VersionInfo.FileVersion -ne "$Version.0"){throw 'Check setup version and filename'}
$key=[Security.Cryptography.CngKey]::Open('CODZ Recompiled release verification v1')
$signer=[Security.Cryptography.ECDsaCng]::new($key)
try {
    $signer.HashAlgorithm=[Security.Cryptography.CngAlgorithm]::Sha256
    $digest=(Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    $data=[Text.Encoding]::ASCII.GetBytes("CODZ-Windows-x64/v1/v$Version/$digest")
    $signature=[Convert]::ToBase64String($signer.SignData($data))
    "CODZ-Windows-v1 $signature"
} finally { $signer.Dispose(); $key.Dispose() }
