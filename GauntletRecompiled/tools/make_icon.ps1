# Generates the program icon (original art, launcher colors): assets/icon.ico (16-256 px) and assets/icon.png.
#   powershell -File tools/make_icon.ps1 -Design monogram|gauntlet|shield [-Preview <sheet.png>]
param([string]$Design = "gauntlet", [string]$Preview = "", [string]$OutDir = "")
Add-Type -AssemblyName System.Drawing
$ErrorActionPreference = "Stop"
if (-not $OutDir) { $OutDir = Join-Path $PSScriptRoot "..\assets" }

function C([string]$hex, [int]$a = 255) { [System.Drawing.Color]::FromArgb($a, [Convert]::ToInt32($hex.Substring(1, 2), 16), [Convert]::ToInt32($hex.Substring(3, 2), 16), [Convert]::ToInt32($hex.Substring(5, 2), 16)) }
$gold = C "#e3b84a"; $goldHi = C "#fff3d0"; $goldLo = C "#8a6a28"; $dark = C "#1a140c"; $dark2 = C "#2a1f0a"; $line = C "#6b5630"

function RoundRect([float]$x, [float]$y, [float]$w, [float]$h, [float]$r) {
    $p = New-Object System.Drawing.Drawing2D.GraphicsPath
    $p.AddArc($x, $y, 2 * $r, 2 * $r, 180, 90); $p.AddArc($x + $w - 2 * $r, $y, 2 * $r, 2 * $r, 270, 90)
    $p.AddArc($x + $w - 2 * $r, $y + $h - 2 * $r, 2 * $r, 2 * $r, 0, 90); $p.AddArc($x, $y + $h - 2 * $r, 2 * $r, 2 * $r, 90, 90)
    $p.CloseFigure(); $p
}
function GoldBrush([float]$y0, [float]$y1) {
    $b = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.PointF 0, $y0), (New-Object System.Drawing.PointF 0, $y1), $goldHi, $goldLo
    $blend = New-Object System.Drawing.Drawing2D.ColorBlend 3
    $blend.Colors = @($goldHi, $gold, $goldLo); $blend.Positions = @([float]0, [float]0.45, [float]1)
    $b.InterpolationColors = $blend; $b
}
function Fill-Gold($g, $path, [float]$y0, [float]$y1, [float]$s) {
    # Dark outline first (reads at small sizes), then the gold fill.
    $o = New-Object System.Drawing.Pen ($dark, [float](10 * $s)); $o.LineJoin = "Round"; $g.DrawPath($o, $path)
    $g.FillPath((GoldBrush $y0 $y1), $path)
}

# Everything is drawn on a 256-unit canvas, scaled to the target size.
function Draw-Icon($g, [int]$size) {
    $s = $size / 256.0
    $g.SmoothingMode = "AntiAlias"; $g.InterpolationMode = "HighQualityBicubic"; $g.PixelOffsetMode = "HighQuality"; $g.TextRenderingHint = "AntiAliasGridFit"
    $g.ScaleTransform($s, $s)
    # Plate: dark rounded square with a gold rim.
    $plate = RoundRect 8 8 240 240 44
    $bg = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.PointF 0, 8), (New-Object System.Drawing.PointF 0, 248), $dark2, $dark
    $g.FillPath($bg, $plate)
    $g.DrawPath((New-Object System.Drawing.Pen ((GoldBrush 8 248), [float]10)), $plate)
    $g.DrawPath((New-Object System.Drawing.Pen ($line, [float]2)), (RoundRect 20 20 216 216 34))

    switch ($Design) {
        "monogram" {
            $font = New-Object System.Drawing.Font ("Georgia", [float]118, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
            $p = New-Object System.Drawing.Drawing2D.GraphicsPath
            $fmt = New-Object System.Drawing.StringFormat; $fmt.Alignment = "Center"; $fmt.LineAlignment = "Center"
            $p.AddString("GL", $font.FontFamily, [int]$font.Style, $font.Size, (New-Object System.Drawing.RectangleF 0, 10, 256, 236), $fmt)
            Fill-Gold $g $p 70 190 1
            # Small ornament lines above and below.
            $pen = New-Object System.Drawing.Pen ($gold, [float]5); $pen.StartCap = "Round"; $pen.EndCap = "Round"
            $g.DrawLine($pen, 78, 58, 178, 58); $g.DrawLine($pen, 78, 200, 178, 200)
            $g.FillEllipse((New-Object System.Drawing.SolidBrush $gold), 120, 50, 16, 16); $g.FillEllipse((New-Object System.Drawing.SolidBrush $gold), 120, 192, 16, 16)
        }
        "gauntlet" {
            # Armoured fist seen from the front: cuff below, back of the hand, four finger plates and the thumb.
            $p = New-Object System.Drawing.Drawing2D.GraphicsPath
            $p.FillMode = "Winding"
            $p.AddPolygon(@((New-Object System.Drawing.PointF 70, 222), (New-Object System.Drawing.PointF 186, 222), (New-Object System.Drawing.PointF 174, 168), (New-Object System.Drawing.PointF 82, 168)))  # cuff
            $p.AddPath((RoundRect 76 110 104 66 14), $false)        # back of the hand
            foreach ($i in 0..3) { $p.AddPath((RoundRect (78 + 25 * $i) 52 24 70 11), $false) }   # fingers
            $p.AddPath((RoundRect 44 112 44 30 13), $false)         # thumb
            $fill = New-Object System.Drawing.Region $p
            $o = New-Object System.Drawing.Pen ($dark, [float]10); $o.LineJoin = "Round"
            $g.DrawPath($o, $p)
            $g.FillRegion((GoldBrush 50 222), $fill)
            # Plate seams and rivets.
            $seam = New-Object System.Drawing.Pen ($goldLo, [float]4)
            foreach ($i in 1..3) { $g.DrawLine($seam, 78 + 25 * $i, 56, 78 + 25 * $i, 118) }
            $g.DrawLine($seam, 80, 88, 178, 88)
            $g.DrawLine($seam, 84, 186, 172, 186)
            $rivet = New-Object System.Drawing.SolidBrush $goldHi
            foreach ($x in 96, 128, 160) { $g.FillEllipse($rivet, $x - 5, 200, 10, 10) }
        }
        "shield" {
            # Sword behind a heater shield.
            $blade = New-Object System.Drawing.Drawing2D.GraphicsPath
            $blade.FillMode = "Winding"
            $blade.AddPolygon(@((New-Object System.Drawing.PointF 120, 64), (New-Object System.Drawing.PointF 128, 30), (New-Object System.Drawing.PointF 136, 64)))
            $blade.AddRectangle((New-Object System.Drawing.RectangleF 120, 60, 16, 120))
            $blade.AddRectangle((New-Object System.Drawing.RectangleF 84, 178, 88, 14))     # cross-guard
            $blade.AddRectangle((New-Object System.Drawing.RectangleF 121, 190, 14, 30))    # grip
            $blade.AddEllipse(116, 214, 24, 24)                                             # pommel
            Fill-Gold $g $blade 30 238 1
            $sh = New-Object System.Drawing.Drawing2D.GraphicsPath
            $sh.AddLine(70, 70, 186, 70)
            $sh.AddBezier(186, 70, 186, 130, 170, 160, 128, 186)
            $sh.AddBezier(128, 186, 86, 160, 70, 130, 70, 70)
            $sh.CloseFigure()
            Fill-Gold $g $sh 70 186 1
            # Inner field with a chevron.
            $in = New-Object System.Drawing.Drawing2D.GraphicsPath
            $in.AddLine(84, 82, 172, 82)
            $in.AddBezier(172, 82, 172, 128, 160, 150, 128, 170)
            $in.AddBezier(128, 170, 96, 150, 84, 128, 84, 82)
            $in.CloseFigure()
            $g.FillPath((New-Object System.Drawing.SolidBrush $dark2), $in)
            $chev = New-Object System.Drawing.Pen ($gold, [float]12); $chev.LineJoin = "Miter"
            $g.DrawLines($chev, @((New-Object System.Drawing.PointF 94, 132), (New-Object System.Drawing.PointF 128, 102), (New-Object System.Drawing.PointF 162, 132)))
        }
    }
}

function Render([int]$size) {
    $bmp = New-Object System.Drawing.Bitmap $size, $size, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp); $g.Clear([System.Drawing.Color]::Transparent)
    Draw-Icon $g $size; $g.Dispose(); $bmp
}

if ($Preview) {
    # One row: the icon at 256 px plus 48, 32 and 16 px, on dark and light backgrounds.
    $sheet = New-Object System.Drawing.Bitmap 560, 280
    $g = [System.Drawing.Graphics]::FromImage($sheet); $g.Clear((C "#202020"))
    $g.FillRectangle((New-Object System.Drawing.SolidBrush (C "#f0f0f0")), 280, 140, 280, 140)
    $g.DrawImage((Render 256), 12, 12, 256, 256)
    $x = 300
    foreach ($sz in 48, 32, 16) {
        $img = Render $sz
        $g.DrawImage($img, $x, 50, $sz, $sz); $g.DrawImage($img, $x, 190, $sz, $sz)
        $x += $sz + 40
    }
    $sheet.Save($Preview, [System.Drawing.Imaging.ImageFormat]::Png)
    "preview $Preview"
    exit 0
}

# .ico with PNG-compressed entries (supported since Windows Vista).
$sizes = 16, 24, 32, 48, 64, 128, 256
$pngs = foreach ($sz in $sizes) { $ms = New-Object System.IO.MemoryStream; (Render $sz).Save($ms, [System.Drawing.Imaging.ImageFormat]::Png); , $ms.ToArray() }
$out = New-Object System.IO.MemoryStream
$w = New-Object System.IO.BinaryWriter $out
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $d = if ($sizes[$i] -ge 256) { 0 } else { $sizes[$i] }
    $w.Write([byte]$d); $w.Write([byte]$d); $w.Write([byte]0); $w.Write([byte]0)
    $w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$pngs[$i].Length); $w.Write([uint32]$offset)
    $offset += $pngs[$i].Length
}
foreach ($p in $pngs) { $w.Write($p) }
$w.Flush()
[System.IO.File]::WriteAllBytes((Join-Path $OutDir "icon.ico"), $out.ToArray())
(Render 256).Save((Join-Path $OutDir "icon.png"), [System.Drawing.Imaging.ImageFormat]::Png)
"wrote icon.ico and icon.png ($Design) to $OutDir"
