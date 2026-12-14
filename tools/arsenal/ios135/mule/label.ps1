Add-Type -AssemblyName System.Drawing
$pic=[Drawing.Bitmap]::new(512,512,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g=[Drawing.Graphics]::FromImage($pic)
$g.SmoothingMode='AntiAlias'
$g.TextRenderingHint='AntiAliasGridFit'
function swatch($c){[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml($c))}
$dark=swatch '#0a1714'
$emerald=swatch '#146548'
$gold=swatch '#ddb960'
$cream=swatch '#fff2bc'
$rust=swatch '#ad3927'
$g.Clear($dark.Color)
$g.FillRectangle($gold,7,7,498,242)
$g.FillRectangle($dark,12,12,488,232)
$g.FillRectangle($emerald,17,17,478,222)
$g.FillRectangle($gold,29,158,454,4)
$g.FillRectangle($dark,18,171,476,67)
function heading($txt,$px,$brush,$x,$y,$family){
    $font=[Drawing.Font]::new($family,$px,[Drawing.FontStyle]::Bold,[Drawing.GraphicsUnit]::Pixel)
    $format=[Drawing.StringFormat]::new()
    $format.Alignment='Center'
    $format.LineAlignment='Center'
    $g.DrawString($txt,$font,$brush,[Drawing.PointF]::new($x,$y),$format)
    $format.Dispose()
    $font.Dispose()
}
heading 'MULE KICK' 91 $dark 259 98 'Impact'
heading 'MULE KICK' 91 $cream 256 94 'Impact'
heading 'EXTRA SLOT    /    4000' 38 $gold 256 204 'Arial Narrow'
$g.FillEllipse($gold,2,258,252,252)
$g.FillEllipse($dark,8,264,240,240)
$g.FillEllipse($emerald,15,271,226,226)
$hoe=[Drawing.Pen]::new($cream,23)
$g.DrawArc($hoe,49,295,158,169,-36,252)
$g.FillRectangle($cream,38,313,47,24)
$g.FillRectangle($cream,171,313,47,24)
foreach($theta in @(0,30,60,90,120,150,180)){
    $a=$theta*[math]::PI/180
    $g.FillEllipse($dark,[int](123+79*[math]::Cos($a)),[int](374+84*[math]::Sin($a)),10,10)
}
heading 'III' 91 $dark 130 383 'Georgia'
heading 'III' 91 $gold 128 380 'Georgia'
$g.FillRectangle($emerald,256,256,256,256)
$g.FillRectangle($dark,263,263,242,242)
$g.FillRectangle($emerald,272,272,224,223)
$g.FillRectangle($gold,284,288,200,6)
$g.FillRectangle($gold,284,477,200,6)
heading 'III' 134 $cream 384 380 'Georgia'
$rnd=[Random]::new(341)
$stains=@([Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(75,26,23,14)),[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(44,184,146,78)))
for($i=0;$i -lt 5600;$i++){
    $x=$rnd.Next(512)
    $y=$rnd.Next(512)
    if($y -gt 255 -and $x -lt 256){continue}
    $g.FillRectangle($stains[$i%2],$x,$y,$rnd.Next(1,4),$rnd.Next(1,4))
}
for($i=0;$i -lt 50;$i++){
    $x=$rnd.Next(512)
    $y=$rnd.Next(200)
    $g.DrawLine([Drawing.Pen]::new($stains[0],1),$x,$y,$x+$rnd.Next(2,12),$y+$rnd.Next(3,23))
}
$g.Flush()
$data=$pic.LockBits([Drawing.Rectangle]::new(0,0,512,512),[Drawing.Imaging.ImageLockMode]::ReadOnly,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
$raw=[byte[]]::new(512*512*4)
[Runtime.InteropServices.Marshal]::Copy($data.Scan0,$raw,0,$raw.Length)
[IO.File]::WriteAllBytes((Join-Path $PSScriptRoot 'label.bgra'),$raw)
$pic.UnlockBits($data)
$g.Dispose()
$pic.Dispose()
