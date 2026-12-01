<#
.SYNOPSIS
    Draws the MoveToDesktop icon and writes a multi-size .ico (and optionally a preview sheet).

.DESCRIPTION
    Two overlapping virtual desktops, with an arrow on the front one: "move the window to
    another desktop". Each size is drawn separately so the small sizes stay crisp.
    Sizes below 256 px are stored as 32-bit bitmaps, 256 px as PNG.
#>
param(
    [string]$OutIco = (Join-Path $PSScriptRoot '..\MoveToDesktop\Resources\icon.ico'),
    [string]$Preview
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

function New-RoundedRect([single]$x, [single]$y, [single]$w, [single]$h, [single]$r) {
    $p = New-Object Drawing.Drawing2D.GraphicsPath
    $d = 2 * $r
    $p.AddArc($x, $y, $d, $d, 180, 90)
    $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
    $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90)
    $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
    $p.CloseFigure()
    return $p
}

function Color([string]$hex, [int]$alpha = 255) {
    $c = [Drawing.ColorTranslator]::FromHtml($hex)
    return [Drawing.Color]::FromArgb($alpha, $c.R, $c.G, $c.B)
}

# Draws one desktop card: body, title bar band, outline.
function Draw-Card($g, $rect, [single]$radius, [string]$body, [string]$bar, [single]$barHeight, [string]$edge, [single]$edgeWidth) {
    $path = New-RoundedRect $rect[0] $rect[1] $rect[2] $rect[3] $radius
    $g.FillPath((New-Object Drawing.SolidBrush (Color $body)), $path)
    if ($barHeight -gt 0) {
        $state = $g.Save()
        $g.SetClip($path)
        $g.FillRectangle((New-Object Drawing.SolidBrush (Color $bar)), $rect[0], $rect[1], $rect[2], $barHeight)
        $g.Restore($state)
    }
    if ($edgeWidth -gt 0) {
        $pen = New-Object Drawing.Pen (Color $edge), $edgeWidth
        $pen.Alignment = [Drawing.Drawing2D.PenAlignment]::Inset
        $g.DrawPath($pen, $path)
    }
    return $path
}

function Render-Icon([int]$size) {
    $bmp = New-Object Drawing.Bitmap $size, $size, ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.Clear([Drawing.Color]::Transparent)
    $s = $size / 256.0
    $g.ScaleTransform($s, $s)

    $small = $size -le 24
    # Outlines must stay about one pixel wide at every size.
    $edge = [Math]::Max(6, 1.0 / $s)
    # Up to 64 px, put edges on whole pixels so they stay sharp.
    $snap = { param([single]$v) if ($size -le 64) { [Math]::Round($v * $s) / $s } else { $v } }
    $snapRect = { param($r) $x1 = & $snap $r[0]; $y1 = & $snap $r[1]; @($x1, $y1, ((& $snap ($r[0] + $r[2])) - $x1), ((& $snap ($r[1] + $r[3])) - $y1)) }

    # Back desktop (top left)
    $back = & $snapRect @(16, 30, 156, 124)
    [void](Draw-Card $g $back 20 '#9DBBEA' '#6F96D6' ($(if ($small) { 0 } else { & $snap 24 })) '#3F6FB8' $edge)

    # Soft shadow under the front desktop (large sizes only)
    $front = & $snapRect @(70, 88, 172, 140)
    if ($size -ge 48) {
        $shadow = New-RoundedRect ($front[0] + 4) ($front[1] + 7) $front[2] $front[3] 22
        $g.FillPath((New-Object Drawing.SolidBrush (Color '#000000' 55)), $shadow)
    }

    # Front desktop (bottom right)
    [void](Draw-Card $g $front 22 '#0F6CBD' '#0A4E8C' ($(if ($small) { 0 } else { & $snap 28 })) '#083F73' $edge)

    # White arrow on the front desktop, pointing right
    $cy = if ($small) { 158 } else { 172 }
    $shaft = if ($small) { 30 } else { 24 }
    $headHalf = if ($small) { 48 } else { 40 }
    $x0 = & $snap 100; $xHead = & $snap 168; $xTip = 216
    $top = & $snap ($cy - $shaft / 2); $bottom = & $snap ($cy + $shaft / 2)
    $arrow = New-Object Drawing.Drawing2D.GraphicsPath
    $arrow.AddPolygon([Drawing.PointF[]]@(
        (New-Object Drawing.PointF $x0, $top),
        (New-Object Drawing.PointF $xHead, $top),
        (New-Object Drawing.PointF $xHead, ($cy - $headHalf)),
        (New-Object Drawing.PointF $xTip, $cy),
        (New-Object Drawing.PointF $xHead, ($cy + $headHalf)),
        (New-Object Drawing.PointF $xHead, $bottom),
        (New-Object Drawing.PointF $x0, $bottom)))
    $g.FillPath([Drawing.Brushes]::White, $arrow)

    $g.Dispose()
    return $bmp
}

# 32-bit BMP icon entry: BITMAPINFOHEADER (height doubled), bottom-up BGRA pixels, AND mask.
function Get-BmpEntry($bmp) {
    $w = $bmp.Width; $h = $bmp.Height
    $ms = New-Object IO.MemoryStream
    $bw = New-Object IO.BinaryWriter $ms
    $bw.Write([int]40); $bw.Write([int]$w); $bw.Write([int]($h * 2)); $bw.Write([int16]1); $bw.Write([int16]32)
    $bw.Write([int]0); $bw.Write([int]0); $bw.Write([int]0); $bw.Write([int]0); $bw.Write([int]0); $bw.Write([int]0)
    for ($y = $h - 1; $y -ge 0; $y--) {
        for ($x = 0; $x -lt $w; $x++) {
            $c = $bmp.GetPixel($x, $y)
            $bw.Write([byte]$c.B); $bw.Write([byte]$c.G); $bw.Write([byte]$c.R); $bw.Write([byte]$c.A)
        }
    }
    $maskRow = [int]([Math]::Ceiling($w / 32.0) * 4)
    for ($y = $h - 1; $y -ge 0; $y--) {
        $row = New-Object byte[] $maskRow
        for ($x = 0; $x -lt $w; $x++) {
            if ($bmp.GetPixel($x, $y).A -eq 0) { $row[[int][Math]::Floor($x / 8)] = $row[[int][Math]::Floor($x / 8)] -bor (0x80 -shr ($x % 8)) }
        }
        $bw.Write($row)
    }
    $bw.Flush()
    return ,$ms.ToArray()   # comma: return the byte[] itself, not its items
}

function Get-PngEntry($bmp) {
    $ms = New-Object IO.MemoryStream
    $bmp.Save($ms, [Drawing.Imaging.ImageFormat]::Png)
    return ,$ms.ToArray()   # comma: return the byte[] itself, not its items
}

$sizes = 16, 20, 24, 32, 40, 48, 64, 256
$images = @{}
$entries = New-Object System.Collections.Generic.List[byte[]]
foreach ($size in $sizes) {
    $bmp = Render-Icon $size
    $images[$size] = $bmp
    $entries.Add([byte[]]$(if ($size -ge 256) { Get-PngEntry $bmp } else { Get-BmpEntry $bmp }))
}

$out = New-Object IO.MemoryStream
$w = New-Object IO.BinaryWriter $out
$w.Write([int16]0); $w.Write([int16]1); $w.Write([int16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $dim = if ($sizes[$i] -ge 256) { 0 } else { $sizes[$i] }
    $w.Write([byte]$dim); $w.Write([byte]$dim); $w.Write([byte]0); $w.Write([byte]0)
    $w.Write([int16]1); $w.Write([int16]32); $w.Write([int]$entries[$i].Length); $w.Write([int]$offset)
    $offset += $entries[$i].Length
}
foreach ($e in $entries) { $w.Write([byte[]]$e) }
$w.Flush()
[IO.File]::WriteAllBytes($OutIco, $out.ToArray())
Write-Host "Wrote $OutIco ($($sizes -join ', ') px)"

if ($Preview) {
    $sheet = New-Object Drawing.Bitmap 900, 520
    $g = [Drawing.Graphics]::FromImage($sheet)
    $g.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
    $g.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::Half
    foreach ($row in @(@{ Y = 0; Bg = '#F3F3F3' }, @{ Y = 260; Bg = '#202020' })) {
        $g.FillRectangle((New-Object Drawing.SolidBrush (Color $row.Bg)), 0, $row.Y, 900, 260)
        $x = 12
        foreach ($size in 16, 20, 24, 32, 48, 64) { $g.DrawImage($images[$size], $x, $row.Y + 12, $size, $size); $x += $size + 14 }
        # 16 and 32 px enlarged 6x / 3x to see the pixels
        $g.DrawImage($images[16], 12, $row.Y + 100, 96, 96)
        $g.DrawImage($images[32], 124, $row.Y + 100, 96, 96)
        $g.DrawImage($images[256], 640, $row.Y + 4, 252, 252)
    }
    $g.Dispose()
    $sheet.Save($Preview, [Drawing.Imaging.ImageFormat]::Png)
    Write-Host "Wrote $Preview"
}
