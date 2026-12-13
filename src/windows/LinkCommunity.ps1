# Windows PowerShell, current user only. Close the game before changing devices.
param([uri]$Origin,[switch]$Listed,[switch]$Unlink,[ValidatePattern("^[A-Za-z0-9_-]{2,30}$")][string]$Name)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Security
$root=Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'COD-Zombies-Recompiled'
$path=Join-Path $root 'community.dat'
$guestSetting=Join-Path $root 'community-guests.opt'
$scope=[Security.Cryptography.DataProtectionScope]::CurrentUser
if ($Unlink) {
    $record=[Text.Encoding]::Unicode.GetString([Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($path),$null,$scope)).Split([char]10)
    try {
        Invoke-RestMethod -Uri ($record[0]+'/api/unlink') -Method Post -ContentType 'application/json' -Headers @{Authorization='Bearer '+$record[1]} -Body '{}' -MaximumRedirection 0 | Out-Null
    } catch {
        Write-Warning 'Server unlink was not confirmed. Ask the hub operator for revocation.'
    }
    Remove-Item -LiteralPath $path
    if(Test-Path -LiteralPath $guestSetting){Remove-Item -LiteralPath $guestSetting}
    Write-Output 'Local reporting is off.'
    exit
}
if (!$Origin -or $Origin.Scheme -ne 'https' -or $Origin.UserInfo -or $Origin.Query -or $Origin.Fragment -or $Origin.AbsolutePath -ne '/' -or $Origin.Authority.Length -gt 240) {throw 'Use the HTTPS origin of your trusted community hub.'}
if (Test-Path -LiteralPath $path) {throw 'Unlink the current device first.'}
if (!$Name) {throw 'Specify the exact Hub name with -Name.'}
if ($Listed){throw 'Transfer preserves visibility. Set your visibility in My account.'}
function Get-HubCodeDigest([string]$Value) {
    $hash=[Security.Cryptography.SHA256]::Create()
    try {return [BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::ASCII.GetBytes($Value))).Replace('-','').ToLowerInvariant()}
    finally {$hash.Dispose()}
}
$secure=Read-Host 'One-time HUB- code only. Never enter a password' -AsSecureString
$ptr=[Runtime.InteropServices.Marshal]::SecureStringToBSTR($secure)
try {
    $code=[Runtime.InteropServices.Marshal]::PtrToStringBSTR($ptr).Trim().ToUpperInvariant()
    if($code -cnotmatch '\AHUB-(?:[A-F0-9]{4}-){5}[A-F0-9]{4}\z'){throw 'Invalid code. Nothing sent.'}
    $raw=$code.Substring(4).Replace('-','')
    $data=$raw.Substring(0,20)
    if((Get-HubCodeDigest "CODZ/check/2/$data").Substring(0,4) -ne $raw.Substring(20)){throw 'Invalid checksum. Nothing sent.'}
    $body=@{proof=(Get-HubCodeDigest "CODZ/proof/2/$data");platform='windows';name=$Name;consent=$true}|ConvertTo-Json -Compress
    $base=$Origin.GetLeftPart([UriPartial]::Authority)
    $reply=Invoke-RestMethod -Uri ($base+'/api/enroll') -ContentType 'application/json' -Method Post -Body $body -MaximumRedirection 0
    if($reply.token -cnotmatch '^[A-Za-z0-9_-]{43}$'){throw 'Invalid response'}
    $bytes=[Text.Encoding]::Unicode.GetBytes($base+[char]10+$reply.token)
    $encrypted=[Security.Cryptography.ProtectedData]::Protect($bytes,$null,$scope)
    [IO.Directory]::CreateDirectory($root)|Out-Null
    if(Test-Path -LiteralPath $guestSetting){Remove-Item -LiteralPath $guestSetting}
    [IO.File]::WriteAllBytes($path,$encrypted)
    Write-Output "Linked $($reply.name). Start a new game to enable public match reporting."
} finally {
    [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($ptr)
    $body=$code=$reply=$bytes=$data=$raw=$null
}
