# Build a synthetic save in memory. Never open a user's profile or a socket.
$ErrorActionPreference='Stop'
Add-Type -Path (Join-Path $PSScriptRoot '../../src/windows/ProgressReader.cs')
function Write-HubFieldName([IO.BinaryWriter]$Writer,[string]$Name) {
    $data=[Text.Encoding]::ASCII.GetBytes($Name)
    $hash=[long]5381
    foreach($b in $data) {$hash=(33*$hash+$b) % 4294967296}
    $Writer.Write([uint32]$hash)
    $Writer.Write($data)
    $Writer.Write([byte]0)
}
function New-HubSample([int]$Kills=10,[int]$Version=0x10800) {
    $stream=[IO.MemoryStream]::new()
    $writer=[IO.BinaryWriter]::new($stream)
    $writer.Write([int]0)
    $writer.Write($Version)
    $stream.Position=32279
    $i=0
    foreach ($name in 'nacht','verruckt','shinonuma','derriese','global') {
        $i++
        $counters=if ($name -eq 'global') {
            @{totalzombiekilled=$Kills;totalscoreacquired=950;totalscorespent=450;total_repairbarricade=1;
              totalnumwavesurvived=4;totaldogkilled=0;totalshotsfire=70;totalplayerrevived=0}
        } else {@{totalzombiekilled=$i;wavereached=2}}
        Write-HubFieldName $writer $name
        $writer.Write([int]$counters.Count)
        foreach($key in $counters.Keys) {
            Write-HubFieldName $writer $key
            $writer.Write([int]$counters[$key])
        }
    }
    $bytes=$stream.ToArray()
    $writer.Dispose()
    $a=1L
    $b=0L
    for($i=4;$i -lt $bytes.Length;$i++) {$a=($a+$bytes[$i])%65521;$b=($b+$a)%65521}
    [BitConverter]::GetBytes([uint32](65536*$b+$a)).CopyTo($bytes,0)
    return ,$bytes
}
function Test-HubRejected([byte[]]$Data) {
    try {[void][ProgressReader]::Summary($Data)}
    catch {if ($_.Exception.GetBaseException() -is [FormatException]) {return};throw}
    throw 'Unsafe save accepted'
}
$good=New-HubSample
$summary=[ProgressReader]::Summary($good)
if($summary.kills -ne 10 -or $summary.maps[2].kills -ne 3 -or $summary.waves -ne 4) {throw 'Wrong summary'}
$good[0]=$good[0] -bxor 1
Test-HubRejected $good
Test-HubRejected (New-HubSample -Kills 11)
Test-HubRejected (New-HubSample -Version 0x10700)
Test-HubRejected ([byte[]]::new(32284))
Write-Output 'PASS Windows save summary, checksum, counter consistency, version and truncation'
