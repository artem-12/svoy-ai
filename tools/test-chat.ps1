# Сквозной тест GUI: запуск, ожидание сервера, ввод сообщения, отправка, скриншот.
param([string]$Out = 'chat-test.png', [string]$Msg = 'Привет! Напиши одно предложение о том, что ты умеешь.')
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public struct PT5 { public int X, Y; }
public struct RR5 { public int L, T, R, B; }
public class U5 {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RR5 r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref PT5 p);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(int f, int x, int y, int d, IntPtr e);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
}
"@
$root = 'C:\Users\tex\Documents\Strata\Workspace\svoy-ai'
Get-Process svoyai, llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 400
$p = Start-Process -FilePath "$root\build\svoyai.exe" -PassThru

# ждём готового сервера (до 150 с)
$ready = $false
for ($i = 0; $i -lt 150; $i++) {
    Start-Sleep -Seconds 1
    $hh = curl.exe -s --max-time 3 http://127.0.0.1:8765/health
    if ($LASTEXITCODE -eq 0 -and $hh) { Write-Host "server ready after $i s"; $ready = $true; break }
}
if (-not $ready) { Write-Host 'server NOT ready'; }

$p.Refresh(); $h = $p.MainWindowHandle
if ($h -eq [IntPtr]::Zero) { Write-Host 'no window handle'; exit 1 }
$null = [U5]::SetForegroundWindow($h); Start-Sleep -Milliseconds 700

$pt = New-Object PT5; $pt.X = 0; $pt.Y = 0
$null = [U5]::ClientToScreen($h, [ref]$pt)

function ClickAt([int]$cx, [int]$cy) {
    [void][U5]::SetCursorPos($pt.X + $cx, $pt.Y + $cy)
    Start-Sleep -Milliseconds 250
    [U5]::mouse_event(2, 0, 0, 0, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 60
    [U5]::mouse_event(4, 0, 0, 0, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 250
}

ClickAt 366 554                      # поле ввода
[System.Windows.Forms.SendKeys]::SendWait($Msg)
Start-Sleep -Milliseconds 300
ClickAt 824 554                      # кнопка «Отправить»
Write-Host 'message sent, waiting for answer...'
Start-Sleep -Seconds 30

# скриншот окна
$null = [U5]::SetForegroundWindow($h); Start-Sleep -Milliseconds 500
$rr = New-Object RR5
$null = [U5]::GetWindowRect($h, [ref]$rr)
$w = $rr.R - $rr.L; $hh2 = $rr.B - $rr.T
$bmp = New-Object System.Drawing.Bitmap $w, $hh2
$g = [System.Drawing.Graphics]::FromImage($bmp)
$hdc = $g.GetHdc()
$null = [U5]::PrintWindow($h, $hdc, 2)
$g.ReleaseHdc($hdc)
$ms = New-Object System.IO.MemoryStream
$bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
$path = Join-Path $root ("build\" + $Out)
[System.IO.File]::WriteAllBytes($path, $ms.ToArray())
Write-Host "saved: $path"