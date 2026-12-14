# Texture compiler. The original JPEGs remain in Downloads, only the game's atlas and UI sprites are packed.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$shield=[Drawing.Image]::FromFile("$HOME/Downloads/st,small,507x507-pad,600x600,f8f8f8.jpg")
$badge=[Drawing.Image]::FromFile("$HOME/Downloads/mule kick.jpg")
function New-AtlasSurface([int]$width,[int]$height,[byte[]]$bytes){
    $im=[Drawing.Bitmap]::new($width,$height,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
    if($bytes){
        $l=$im.LockBits([Drawing.Rectangle]::new(0,0,$width,$height),'WriteOnly','Format32bppArgb')
        [Runtime.InteropServices.Marshal]::Copy($bytes,0,$l.Scan0,$bytes.Length)
        $im.UnlockBits($l)
    }
    return $im
}
function Write-AtlasSurface($im,$name){
    $l=$im.LockBits([Drawing.Rectangle]::new(0,0,$im.Width,$im.Height),'ReadOnly','Format32bppArgb')
    $raw=[byte[]]::new($im.Width*$im.Height*4)
    [Runtime.InteropServices.Marshal]::Copy($l.Scan0,$raw,0,$raw.Length)
    $im.UnlockBits($l)
    [IO.File]::WriteAllBytes("$PSScriptRoot/$name.bgra",$raw)
}
$tex=New-AtlasSurface 512 512
$g=[Drawing.Graphics]::FromImage($tex)
$g.Clear([Drawing.Color]::FromArgb(20,54,33))
# Narrow, ribbed metal trim below the circular light.
foreach($stripe in 10,80,150,220){
    $g.FillRectangle([Drawing.Brushes]::DarkSlateGray,0,$stripe,512,24)
    $g.FillRectangle([Drawing.Brushes]::Silver,0,$stripe,512,7)
}
$g.FillRectangle([Drawing.Brushes]::DarkSlateGray,263,266,239,236)
$g.InterpolationMode='HighQualityBicubic'
$g.DrawImage($badge,[Drawing.Rectangle]::new(0,256,256,256),[Drawing.Rectangle]::new(45,28,374,376),'Pixel')
$g.FillRectangle([Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(20,73,40)),271,272,227,223)
$g.Dispose()
$hud=New-AtlasSurface 128 128
$g=[Drawing.Graphics]::FromImage($hud)
$g.InterpolationMode='HighQualityBicubic'
$clip=[Drawing.Drawing2D.GraphicsPath]::new()
$clip.AddPolygon([Drawing.Point[]]@([Drawing.Point]::new(1,2),[Drawing.Point]::new(127,2),[Drawing.Point]::new(127,90),[Drawing.Point]::new(64,127),[Drawing.Point]::new(1,90)))
$g.SetClip($clip)
$g.DrawImage($shield,[Drawing.Rectangle]::new(0,0,128,128),[Drawing.Rectangle]::new(53,53,494,488),'Pixel')
$g.Dispose();$clip.Dispose()
$hud.Save("$PSScriptRoot/mk-hud.png",[Drawing.Imaging.ImageFormat]::Png)
Write-AtlasSurface $hud shield
$g=[Drawing.Graphics]::FromImage($tex)
$g.InterpolationMode='HighQualityBicubic'
$g.DrawImage($hud,[Drawing.Rectangle]::new(315,284,138,200))
$g.Dispose();Write-AtlasSurface $tex sign
# Hand sprite from the iOS 1.5.0 game UI.
$ui=New-AtlasSurface 512 1024 ([IO.File]::ReadAllBytes("$PSScriptRoot/ui.rgba"))
$hand=New-AtlasSurface 64 64
$g=[Drawing.Graphics]::FromImage($hand)
$g.InterpolationMode='HighQualityBicubic'
$g.DrawImage($ui,[Drawing.Rectangle]::new(0,0,64,64),[Drawing.Rectangle]::new(436,857,49,49),'Pixel')
$g.Dispose()
$hand.Save("$PSScriptRoot/mk-use.png",[Drawing.Imaging.ImageFormat]::Png)
Write-AtlasSurface $hand hand
foreach($surface in $tex,$hud,$shield,$badge,$ui,$hand){$surface.Dispose()}
