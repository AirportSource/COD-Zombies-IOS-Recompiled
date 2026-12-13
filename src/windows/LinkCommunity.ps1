# Windows PowerShell, current user only. Close the game before changing devices.
param([uri]$Origin,[switch]$Listed,[switch]$Unlink)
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
Write-Output "This shares public hosted rooms and game progress with $($Origin.Authority). Your profile will be listed: $($Listed.IsPresent)."
$secure=Read-Host 'Enter the one-time pairing code to opt in' -AsSecureString
$ptr=[Runtime.InteropServices.Marshal]::SecureStringToBSTR($secure)
try {
    $code=[Runtime.InteropServices.Marshal]::PtrToStringBSTR($ptr)
    $body=@{code=$code.Trim();platform='windows';listed=$Listed.IsPresent}|ConvertTo-Json -Compress
    $base=$Origin.GetLeftPart([UriPartial]::Authority)
    $reply=Invoke-RestMethod -Uri ($base+'/api/link') -ContentType 'application/json' -Method Post -Body $body -MaximumRedirection 0
    if($reply.token -cnotmatch '^[A-Za-z0-9_-]{43}$'){throw 'Invalid response'}
    $bytes=[Text.Encoding]::Unicode.GetBytes($base+[char]10+$reply.token)
    $encrypted=[Security.Cryptography.ProtectedData]::Protect($bytes,$null,$scope)
    [IO.Directory]::CreateDirectory($root)|Out-Null
    if(Test-Path -LiteralPath $guestSetting){Remove-Item -LiteralPath $guestSetting}
    [IO.File]::WriteAllBytes($path,$encrypted)
    Write-Output "Linked $($reply.name). Start a new game to enable public match reporting."
} finally {
    [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($ptr)
    $body=$code=$reply=$bytes=$null
}
