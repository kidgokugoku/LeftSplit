# Compile the small two-piece taskbar mark as a multi-resolution ICO.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$sizes = @(16,20,24,32,40,48,64,128,256)
$streams = foreach($size in $sizes) {
    $bitmap = [Drawing.Bitmap]::new($size,$size)
    $g = [Drawing.Graphics]::FromImage($bitmap)
    $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $s = [single]($size/32)
    $g.ScaleTransform($s,$s)
    function Draw-Segment([string]$color, [int]$y, [int]$h) {
        $brush = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml($color))
        $p = [Drawing.Drawing2D.GraphicsPath]::new()
        $p.AddArc(7,$y,8,8,180,90)
        $p.AddArc(17,$y,8,8,270,90)
        $p.AddArc(17,($y+$h-8),8,8,0,90)
        $p.AddArc(7,($y+$h-8),8,8,90,90)
        $p.CloseFigure()
        $g.FillPath($brush,$p)
        $p.Dispose()
        $brush.Dispose()
    }
    Draw-Segment '#4496FF' 1 17
    Draw-Segment '#24CCAD' 21 10
    $stream=[IO.MemoryStream]::new()
    $bitmap.Save($stream,[Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose()
    $bitmap.Dispose()
    $stream
}
$w=[IO.BinaryWriter]::new([IO.File]::Create((Join-Path $PSScriptRoot '..\build\LeftSplit.ico')))
try {
    $w.Write([uint16]0)
    $w.Write([uint16]1)
    $w.Write([uint16]$sizes.Count)
    $offset=6+16*$sizes.Count
    for($i=0;$i -lt $sizes.Count;$i++) {
        $side=[byte]($sizes[$i]%256)
        $w.Write($side)
        $w.Write($side)
        $w.Write([uint16]0)
        $w.Write([uint16]1)
        $w.Write([uint16]32)
        $w.Write([uint32]$streams[$i].Length)
        $w.Write([uint32]$offset)
        $offset+=$streams[$i].Length
    }
    foreach ($stream in $streams) {
        $w.Write($stream.ToArray())
        $stream.Dispose()
    }
} finally { $w.Dispose() }
