# Тест Pro-ветки: саммари -> апселл -> активация ключа -> саммари работает.
param([string]$Out = 'pro-test.png', [string]$Key = 'SVOY-V5MS-JB67-CWYM-8RE')
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public struct PT6 { public int X, Y; }
public struct RR6 { public int L, T, R, B; }
public class U6 {
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref PT6 p);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(int f, int x, int y, int d, IntPtr e);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RR6 r);
}
"@
$root = 'C:\Users\tex\Documents\Strata\Workspace\svoy-ai'
Get-Process svoyai, llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 400
$p = Start-Process -FilePath "$root\build\svoyai.exe" -PassThru
for ($i = 0; $i -lt 150; $i++) {
    Start-Sleep -Seconds 1
    $hh = curl.exe -s --max-time 3 http://127.0.0.1:8765/health
    if ($LASTEXITCODE -eq 0 -and $hh) { Write-Host "server ready after $i s"; break }
}
$p.Refresh(); $h = $p.MainWindowHandle
if ($h -eq [IntPtr]::Zero) { Write-Host 'no window'; exit 1 }
$null = [U6]::SetForegroundWindow($h); Start-Sleep -Milliseconds 700
$pt = New-Object PT6; $pt.X = 0; $pt.Y = 0
$null = [U6]::ClientToScreen($h, [ref]$pt)
function ClickAt([int]$cx, [int]$cy) {
    [void][U6]::SetCursorPos($pt.X + $cx, $pt.Y + $cy)
    Start-Sleep -Milliseconds 250
    [U6]::mouse_event(2, 0, 0, 0, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 60
    [U6]::mouse_event(4, 0, 0, 0, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 400
}

ClickAt 95 18                                  # вкладка «Саммари»
Start-Sleep -Milliseconds 400
ClickAt 462 160                                # поле ввода саммари
[System.Windows.Forms.SendKeys]::SendWait('Кратко: локальная нейросеть отвечает без облака, только на ПК пользователя.')
Start-Sleep -Milliseconds 300
ClickAt 136 301                                # «Сделать саммари (Pro)»
Start-Sleep -Milliseconds 900
[System.Windows.Forms.SendKeys]::SendWait('{ENTER}')   # апселл: «Да»
Start-Sleep -Milliseconds 900
[System.Windows.Forms.SendKeys]::SendWait($Key)         # ключ в диалоге
Start-Sleep -Milliseconds 300
[System.Windows.Forms.SendKeys]::SendWait('{ENTER}')   # «Активировать»
Start-Sleep -Milliseconds 900
[System.Windows.Forms.SendKeys]::SendWait('{ENTER}')   # «Pro активирован» OK
Start-Sleep -Seconds 25

$null = [U6]::SetForegroundWindow($h); Start-Sleep -Milliseconds 500
$rr = New-Object RR6
$null = [U6]::GetWindowRect($h, [ref]$rr)
$bmp = New-Object System.Drawing.Bitmap ($rr.R - $rr.L), ($rr.B - $rr.T)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$hdc = $g.GetHdc()
$null = [U6]::PrintWindow($h, $hdc, 2)
$g.ReleaseHdc($hdc)
$ms = New-Object System.IO.MemoryStream
$bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
$path = Join-Path $root ("build\" + $Out)
[System.IO.File]::WriteAllBytes($path, $ms.ToArray())
Write-Host "saved: $path"
Write-Host "license file:"
Get-Content "$env:APPDATA\SvoyAI\license.txt" -ErrorAction SilentlyContinue