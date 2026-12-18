# PropMaker : genere le decor "rock" (un rocher qui tombe), en pixel art.
# Usage : powershell -ExecutionPolicy Bypass -File make_rock.ps1 [-OutDir <dossier>]
# Par defaut ecrit res/props/rock/rock.png (4 images de 32x32 cote a cote : le rocher tourne d'un quart de
# tour a chaque image) et res/props/rock/prop.json. Tu peux remplacer rock.png par ta propre image :
# le jeu ne fait que la charger, d'apres prop.json.
param([string]$OutDir = (Join-Path $PSScriptRoot "..\..\props\rock"))

Add-Type -AssemblyName System.Drawing

$small = 16          # le rocher est dessine en 16x16 pixels...
$size = 32           # ...puis agrandi x2 sans lissage (gros pixels nets)
$frames = 4

# Couleurs : gris-brun de la grotte, ombre, reflet, contour
$outline = [System.Drawing.Color]::FromArgb(255, 40, 34, 38)
$base    = [System.Drawing.Color]::FromArgb(255, 122, 108, 104)
$shadow  = [System.Drawing.Color]::FromArgb(255, 86, 74, 74)
$light   = [System.Drawing.Color]::FromArgb(255, 168, 154, 146)
$crack   = [System.Drawing.Color]::FromArgb(255, 64, 54, 56)

# Le rocher : une forme irreguliere (pixels du contour interieur), puis ombre en bas a droite et reflet en haut a gauche.
function New-Rock {
    $bmp = New-Object System.Drawing.Bitmap($small, $small, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::None
    $g.Clear([System.Drawing.Color]::Transparent)

    $shape = [System.Drawing.Point[]]@(
        [System.Drawing.Point]::new(5, 1), [System.Drawing.Point]::new(10, 1), [System.Drawing.Point]::new(13, 4),
        [System.Drawing.Point]::new(14, 9), [System.Drawing.Point]::new(12, 13), [System.Drawing.Point]::new(7, 14),
        [System.Drawing.Point]::new(3, 13), [System.Drawing.Point]::new(1, 9), [System.Drawing.Point]::new(2, 4))
    $g.FillPolygon((New-Object System.Drawing.SolidBrush($base)), $shape)

    # Ombre : la moitie bas-droite de la forme
    $shade = [System.Drawing.Point[]]@(
        [System.Drawing.Point]::new(14, 8), [System.Drawing.Point]::new(12, 13), [System.Drawing.Point]::new(7, 14),
        [System.Drawing.Point]::new(3, 13), [System.Drawing.Point]::new(6, 11), [System.Drawing.Point]::new(11, 9))
    $g.FillPolygon((New-Object System.Drawing.SolidBrush($shadow)), $shade)

    # Reflet en haut a gauche
    $glint = [System.Drawing.Point[]]@(
        [System.Drawing.Point]::new(5, 3), [System.Drawing.Point]::new(8, 3), [System.Drawing.Point]::new(6, 6),
        [System.Drawing.Point]::new(4, 6))
    $g.FillPolygon((New-Object System.Drawing.SolidBrush($light)), $glint)

    # Une fissure
    $pen = New-Object System.Drawing.Pen($crack, 1)
    $g.DrawLines($pen, [System.Drawing.Point[]]@(
        [System.Drawing.Point]::new(9, 5), [System.Drawing.Point]::new(8, 8), [System.Drawing.Point]::new(10, 10)))

    # Contour sombre
    $g.DrawPolygon((New-Object System.Drawing.Pen($outline, 1)), $shape)
    $g.Dispose()
    return $bmp
}

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$rock = New-Rock
$sheet = New-Object System.Drawing.Bitmap(($size * $frames), $size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [System.Drawing.Graphics]::FromImage($sheet)
$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
$g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::Half
$g.Clear([System.Drawing.Color]::Transparent)
$rotations = @(
    [System.Drawing.RotateFlipType]::RotateNoneFlipNone, [System.Drawing.RotateFlipType]::Rotate90FlipNone,
    [System.Drawing.RotateFlipType]::Rotate180FlipNone, [System.Drawing.RotateFlipType]::Rotate270FlipNone)
for ($i = 0; $i -lt $frames; $i++) {
    $frame = $rock.Clone()
    $frame.RotateFlip($rotations[$i])
    $g.DrawImage($frame, (New-Object System.Drawing.Rectangle(($i * $size), 0, $size, $size)))
    $frame.Dispose()
}
$g.Dispose()
$sheet.Save((Join-Path $OutDir "rock.png"), [System.Drawing.Imaging.ImageFormat]::Png)
$sheet.Dispose()
$rock.Dispose()

# La description du decor, lue par le jeu (PropHelper)
@'
{
  "image": "rock.png",
  "frameSize": [32, 32],
  "durations": [0.08, 0.08, 0.08, 0.08],
  "loop": true,
  "origin": [16, 28],
  "scale": 2
}
'@ | Set-Content -Path (Join-Path $OutDir "prop.json") -Encoding ASCII

Write-Host "Ecrit dans $OutDir : rock.png ($frames images de ${size}x${size}) et prop.json"
