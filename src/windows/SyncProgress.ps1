# Preview by default. Never send a save or use a game login to authenticate.
[CmdletBinding(DefaultParameterSetName='Preview')]
param(
    [Parameter(ParameterSetName='Publish',Mandatory)][switch]$Publish,
    [Parameter(ParameterSetName='Remove',Mandatory)][switch]$Remove,
    [Parameter(ParameterSetName='Preview')][switch]$LegacyPreview
)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Security
$scope=[Security.Cryptography.DataProtectionScope]::CurrentUser
$folder=if ($LegacyPreview) {'CODZombies-PC'} else {'COD-Zombies-Recompiled'}
$root=Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) $folder
if (!$Remove) {
    if (!('ProgressReader' -as [type])) {Add-Type -Path (Join-Path $PSScriptRoot 'ProgressReader.cs')}
    $slots=Get-ChildItem -LiteralPath $root -File | Where-Object {$_.Name -match '^online[0-3]\.dat$'} | Sort-Object LastWriteTimeUtc -Descending
    $summary=$null
    foreach ($slot in $slots) {
        if ($slot.Length -gt 270336) {continue}
        $data=$null
        try {
            $data=[Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($slot.FullName),$null,$scope)
            $summary=[ProgressReader]::Summary($data)
            break
        } catch {continue}
        finally {if ($data) {[Array]::Clear($data,0,$data.Length)}}
    }
    if (!$summary) {throw 'No complete supported progress found. Nothing was sent.'}
    $body=$summary | ConvertTo-Json -Compress -Depth 4
    if (!$Publish) {Write-Output $body;return}
} else {$body='{}'}
$link=Join-Path $root 'community.dat'
$record=[Text.Encoding]::Unicode.GetString([Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($link),$null,$scope)).Split([char]10)
$origin=[uri]$record[0]
if ($origin.Scheme -ne 'https' -or $origin.UserInfo -or $origin.Query -or $origin.Fragment -or $origin.AbsolutePath -ne '/' -or $record[1] -cnotmatch '^[A-Za-z0-9_-]{43}$') {throw 'Invalid Hub link'}
$endpoint=if ($Remove) {'/api/progress/remove'} else {'/api/progress'}
Invoke-RestMethod -Uri ($origin.GetLeftPart([UriPartial]::Authority)+$endpoint) -ContentType 'application/json' -Method Post -MaximumRedirection 0 -Body $body -Headers @{Authorization='Bearer '+$record[1]} | Out-Null
Write-Output 'Shared progress updated.'
