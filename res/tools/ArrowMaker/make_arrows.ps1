# ArrowMaker : genere les 10 morceaux de la fleche de deplacement (24x24, fond transparent).
# Usage : powershell -ExecutionPolicy Bypass -File make_arrows.ps1 [-OutDir <dossier>]
# Par defaut les PNG sont ecrits dans res/ui/arrows/. Tu peux aussi les redessiner a la main :
# le jeu ne fait que les charger (un fichier par morceau, memes noms).
param([string]$OutDir = (Join-Path $PSScriptRoot "..\..\ui\arrows"))

Add-Type -AssemblyName System.Drawing

$size = 24
$c = 12                                              # centre de la case
$fill = [System.Drawing.Color]::FromArgb(255, 110, 185, 255)   # bleu clair
$edge = [System.Drawing.Color]::FromArgb(255, 255, 255, 255)   # bord blanc
$bandWidth = 8                                       # largeur de la bande bleue
$edgeWidth = 12                                      # largeur avec le bord blanc

# Points ou la bande touche le bord de la case
$sides = @{
    top    = [System.Drawing.PointF]::new($c, 0)
    bottom = [System.Drawing.PointF]::new($c, $size)
    left   = [System.Drawing.PointF]::new(0, $c)
    right  = [System.Drawing.PointF]::new($size, $c)
}
$center = [System.Drawing.PointF]::new($c, $c)

function New-Canvas {
    $bmp = New-Object System.Drawing.Bitmap($size, $size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.Clear([System.Drawing.Color]::Transparent)
    return @($bmp, $g)
}

# Bande qui part du bord $from, passe par le centre, et va vers le bord $to (ou s'arrete au centre).
function Draw-Band($g, [string]$from, [string]$to) {
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    if ($to) {
        $path.AddLines([System.Drawing.PointF[]]@($sides[$from], $center, $sides[$to]))
    } else {
        $path.AddLine($sides[$from], $center)
    }
    foreach ($pair in @(@($edge, $edgeWidth), @($fill, $bandWidth))) {
        $pen = New-Object System.Drawing.Pen($pair[0], $pair[1])
        $pen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
        $pen.StartCap = [System.Drawing.Drawing2D.LineCap]::Flat
        $pen.EndCap = if ($to) { [System.Drawing.Drawing2D.LineCap]::Flat } else { [System.Drawing.Drawing2D.LineCap]::Square }
        $g.DrawPath($pen, $path)
        $pen.Dispose()
    }
    $path.Dispose()
}

# Pointe triangulaire qui pointe a l'oppose du bord $from.
function Draw-Head($g, [string]$from) {
    # Triangle pointant vers le bas, puis tourne selon le cote d'arrivee
    $pts = [System.Drawing.PointF[]]@(
        [System.Drawing.PointF]::new(2, 9), [System.Drawing.PointF]::new(22, 9), [System.Drawing.PointF]::new(12, 22))
    $angle = @{ top = 0; right = 90; bottom = 180; left = 270 }[$from]
    $m = New-Object System.Drawing.Drawing2D.Matrix
    $m.RotateAt($angle, $center)
    $m.TransformPoints($pts)
    $edgePen = New-Object System.Drawing.Pen($edge, 2.5)
    $edgePen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
    $brush = New-Object System.Drawing.SolidBrush($fill)
    $g.FillPolygon($brush, $pts)
    $g.DrawPolygon($edgePen, $pts)
    $brush.Dispose(); $edgePen.Dispose(); $m.Dispose()
}

New-Item -ItemType Directory -Force $OutDir | Out-Null

$pieces = [ordered]@{
    "head_from_top"       = @("top", $null, $true)
    "head_from_bottom"    = @("bottom", $null, $true)
    "head_from_left"      = @("left", $null, $true)
    "head_from_right"     = @("right", $null, $true)
    "horizontal"          = @("left", "right", $false)
    "vertical"            = @("top", "bottom", $false)
    "corner_top_right"    = @("top", "right", $false)
    "corner_top_left"     = @("top", "left", $false)
    "corner_bottom_right" = @("bottom", "right", $false)
    "corner_bottom_left"  = @("bottom", "left", $false)
}

foreach ($name in $pieces.Keys) {
    $from, $to, $isHead = $pieces[$name]
    $bmp, $g = New-Canvas
    if ($isHead) {
        Draw-Band $g $from $null
        Draw-Head $g $from
    } else {
        Draw-Band $g $from $to
    }
    $file = Join-Path $OutDir "$name.png"
    $bmp.Save($file, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
    Write-Output "ecrit : $file"
}
