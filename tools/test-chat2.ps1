# Точечный тест чата: надёжный клик по полю + Enter.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type @"
using System;
using System.Runtime.InteropServices;
public struct PT7 { public int X, Y; }
public struct RR7 { public int L, T, R, B; }
public class U7 {
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref PT7 p);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(int f, int x, int y, int d, IntPtr e);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RR7 r);
}
"@
$root = 'C:\Users\tex\Documents\Strata\Workspace\svoy-ai'
Get-Process svoyai, llama-server -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 400
Remove-Item "$env:APPDATA\SvoyAI\debug.log" -ErrorAction SilentlyContinue
$p = Start-Process -FilePath "$root\build\svoyai.exe" -PassThru
for ($i = 0; $i -lt 150; $i++) {
    Start-Sleep -Seconds 1
    $hh = curl.exe -s --max-time 3 http://127.0.0.1:8765/health
    if ($LASTEXITCODE -eq 0 -and $hh) { Write-Host "server ready after $i s"; break }
}
$p.Refresh(); $h = $p.MainWindowHandle
if ($h -eq [IntPtr]::Zero) { Write-Host 'no window'; exit 1 }
$null = [U7]::SetForegroundWindow($h); Start-Sleep -Milliseconds 800
$pt = New-Object PT7; $pt.X = 0; $pt.Y = 0
$null = [U7]::ClientToScreen($h, [ref]$pt)
function ClickAt([int]$cx, [int]$cy) {
    [void][U7]::SetCursorPos($pt.X + $cx, $pt.Y + $cy)
    Start-Sleep -Milliseconds 250
    [U7]::mouse_event(2, 0, 0, 0, [IntPtr]::Zero); Start-Sleep -Milliseconds 70
    [U7]::mouse_event(4, 0, 0, 0, [IntPtr]::Zero); Start-Sleep -Milliseconds 400
}
$null = [U7]::SetForegroundWindow($h); Start-Sleep -Milliseconds 500
ClickAt 388 592
Start-Sleep -Milliseconds 400
ClickAt 388 592
Start-Sleep -Milliseconds 600
[System.Windows.Forms.SendKeys]::SendWait('hi')
Start-Sleep -Milliseconds 500
[System.Windows.Forms.SendKeys]::SendWait('{ENTER}')
Write-Host 'sent via Enter, waiting...'
Start-Sleep -Seconds 50
$null = [U7]::SetForegroundWindow($h); Start-Sleep -Milliseconds 500
$rr = New-Object RR7; $null = [U7]::GetWindowRect($h, [ref]$rr)
$bmp = New-Object System.Drawing.Bitmap ($rr.R - $rr.L), ($rr.B - $rr.T)
$g = [System.Drawing.Graphics]::FromImage($bmp); $hdc = $g.GetHdc()
$null = [U7]::PrintWindow($h, $hdc, 2); $g.ReleaseHdc($hdc)
$bmp.Save("$root\build\chat2.png", [System.Drawing.Imaging.ImageFormat]::Png)
Write-Host 'saved chat2.png'
Write-Output '--- chatSend/curlEnd log ---'
Get-Content "$env:APPDATA\SvoyAI\debug.log" -Encoding UTF8 | Select-String 'chatSend|curlEnd' | Select-Object -Last 8