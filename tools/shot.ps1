# Снимок окна «Свой ИИ»: .\tools\shot.ps1 <имя файла.png> [секунд ожидания]
param([string]$Out = 'shot.png', [int]$WaitSec = 30)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms,System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public struct RECT3 { public int Left, Top, Right, Bottom; }
public class WinU3 {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT3 r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
}
"@
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
Get-Process svoyai -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 400
$exe = Join-Path $root 'build\svoyai.exe'
$p = Start-Process -FilePath $exe -PassThru
Start-Sleep -Seconds $WaitSec
$p.Refresh()
$h = $p.MainWindowHandle
if ($h -eq [IntPtr]::Zero) { Write-Host 'no window handle'; exit 1 }
[WinU3]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 900
$r = New-Object RECT3
[WinU3]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.Right - $r.Left; $hh = $r.Bottom - $r.Top
$bmp = New-Object System.Drawing.Bitmap $w, $hh
$g = [System.Drawing.Graphics]::FromImage($bmp)
$hdc = $g.GetHdc()
$null = [WinU3]::PrintWindow($h, $hdc, 2)
$g.ReleaseHdc($hdc)
$ms = New-Object System.IO.MemoryStream
$bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
$path = Join-Path $root ("build\" + $Out)
[System.IO.File]::WriteAllBytes($path, $ms.ToArray())
$g.Dispose(); $bmp.Dispose(); $ms.Dispose()
Write-Host "saved: $path"