# Рисуем иконку «Свой ИИ»: 64x64, 32 bpp, классический ICO (читается windres и Windows).
# Тёмный скруглённый квадрат +cyan-«исkra» (кольцо с лучами и белой точкой в центре).
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$dir = Join-Path $root 'res'
if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }

$S = 64
$bmp = New-Object System.Drawing.Bitmap $S,$S
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear([System.Drawing.Color]::Transparent)

# фон — скруглённый тёмный квадрат
$bg = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255,24,26,32))
$path = New-Object System.Drawing.Drawing2D.GraphicsPath
$path.AddArc(2,2,20,20,180,90); $path.AddArc($S-22,2,20,20,270,90)
$path.AddArc($S-22,$S-22,20,20,0,90); $path.AddArc(2,$S-22,20,20,90,90)
$path.CloseFigure()
$g.FillPath($bg, $path)

# cyan-кольцо (ядро «искры»)
$pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(255,64,200,255)), 4
$g.DrawEllipse($pen, 18, 18, 28, 28)

# лучи вокруг кольца
$pen2 = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(255,64,200,255)), 3
$g.DrawLine($pen2, 32, 4, 32, 13)
$g.DrawLine($pen2, 32, 51, 32, 60)
$g.DrawLine($pen2, 4, 32, 13, 32)
$g.DrawLine($pen2, 51, 32, 60, 32)
$g.DrawLine($pen2, 12, 12, 19, 19)
$g.DrawLine($pen2, 52, 52, 45, 45)
$g.DrawLine($pen2, 52, 12, 45, 19)
$g.DrawLine($pen2, 12, 52, 19, 45)

# белая точка в центре
$dot = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255,240,240,245))
$g.FillEllipse($dot, 27, 27, 10, 10)
$g.Dispose()

# --- ICO: ICONDIR + ICONDIRENTRY + BITMAPINFOHEADER + BGRA(вниз-вверх) + AND-маска
$ms = New-Object System.IO.MemoryStream
$bw = New-Object System.IO.BinaryWriter $ms
$bw.Write([UInt16]0); $bw.Write([UInt16]1); $bw.Write([UInt16]1)

$dibSize = 40 + $S*$S*4 + $S*(($S/8))          # заголовок + пиксели + маска (8 байт на строку)
$bw.Write([Byte]$S); $bw.Write([Byte]$S)
$bw.Write([Byte]0); $bw.Write([Byte]0)                            # bColorCount, bReserved
$bw.Write([UInt16]1); $bw.Write([UInt16]32)
$bw.Write([UInt32]$dibSize)
$bw.Write([UInt32]22)

$bw.Write([UInt32]40)
$bw.Write([Int32]$S); $bw.Write([Int32]($S*2))
$bw.Write([UInt16]1); $bw.Write([UInt16]32)
$bw.Write([UInt32]0)
$bw.Write([UInt32]($S*$S*4))
$bw.Write([Int32]0); $bw.Write([Int32]0)
$bw.Write([UInt32]0); $bw.Write([UInt32]0)

for ($y = $S-1; $y -ge 0; $y--) {
    for ($x = 0; $x -lt $S; $x++) {
        $c = $bmp.GetPixel($x, $y)
        $bw.Write([Byte]$c.B); $bw.Write([Byte]$c.G); $bw.Write([Byte]$c.R); $bw.Write([Byte]$c.A)
    }
}
$bmp.Dispose()
$maskRow = New-Object byte[] ($S * ($S / 8))   # AND-маска пустая (прозрачность берём из альфы)
$bw.Write($maskRow)
$bw.Flush()
$icoPath = Join-Path $dir 'app.ico'
[System.IO.File]::WriteAllBytes($icoPath, $ms.ToArray())
$bw.Close()
Write-Host ("ok: {0} ({1} bytes)" -f $icoPath, (Get-Item $icoPath).Length)