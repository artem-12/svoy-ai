# Комплексный тест v1.1: тёмный UI, переключатель RU/EN, чат, транскрибация.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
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
$p = Start-Process -FilePath "$root\build\svoyai.exe" -PassThru

$ready = $false
for ($i = 0; $i -lt 150; $i++) {
    Start-Sleep -Seconds 1
    $hh = curl.exe -s --max-time 3 http://127.0.0.1:8765/health
    if ($LASTEXITCODE -eq 0 -and $hh) { Write-Host "server ready after $i s"; $ready = $true; break }
}
if (-not $ready) { Write-Host 'server NOT ready' }

$p.Refresh(); $h = $p.MainWindowHandle
if ($h -eq [IntPtr]::Zero) { Write-Host 'no window'; exit 1 }
$null = [U7]::SetForegroundWindow($h); Start-Sleep -Milliseconds 700
$pt = New-Object PT7; $pt.X = 0; $pt.Y = 0
$null = [U7]::ClientToScreen($h, [ref]$pt)

function ClickAt([int]$cx, [int]$cy) {
    [void][U7]::SetCursorPos($pt.X + $cx, $pt.Y + $cy)
    Start-Sleep -Milliseconds 220
    [U7]::mouse_event(2, 0, 0, 0, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 60
    [U7]::mouse_event(4, 0, 0, 0, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 350
}
function Shot([string]$name) {
    $null = [U7]::SetForegroundWindow($h); Start-Sleep -Milliseconds 500
    $rr = New-Object RR7
    $null = [U7]::GetWindowRect($h, [ref]$rr)
    $bmp = New-Object System.Drawing.Bitmap ($rr.R - $rr.L), ($rr.B - $rr.T)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $g.GetHdc()
    $null = [U7]::PrintWindow($h, $hdc, 2)
    $g.ReleaseHdc($hdc)
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    [System.IO.File]::WriteAllBytes((Join-Path $root ("build\" + $name)), $ms.ToArray())
    Write-Host "saved: $name"
}

# 1) RU-интерфейс
Shot 'v11-ru.png'

# 2) переключить на EN
ClickAt 922 27          # кнопка языка
Start-Sleep -Milliseconds 600
Shot 'v11-en.png'

# 3) чат на английском
ClickAt 91 73           # вкладка Chat
Start-Sleep -Milliseconds 400
ClickAt 388 592         # поле ввода
[System.Windows.Forms.SendKeys]::SendWait('Write one short sentence about local AI.')
Start-Sleep -Milliseconds 300
ClickAt 860 592         # кнопка Send
Write-Host 'chat sent (EN), waiting...'
Start-Sleep -Seconds 25
Shot 'v11-chat-en.png'

# 4) вернуться на RU
ClickAt 922 27
Start-Sleep -Milliseconds 600

# 5) транскрибация
ClickAt 407 73          # вкладка Транскрибация
Start-Sleep -Milliseconds 400
ClickAt 832 116         # «Выбрать файл…»
Start-Sleep -Milliseconds 1200
[System.Windows.Forms.SendKeys]::SendWait('C:\Users\tex\Documents\Strata\Workspace\voices\silero_baya.wav')
Start-Sleep -Milliseconds 300
[System.Windows.Forms.SendKeys]::SendWait('{ENTER}')
Start-Sleep -Milliseconds 800
ClickAt 156 162         # «Транскрибировать (Pro)»
Write-Host 'transcribe started, waiting...'
Start-Sleep -Seconds 60
Shot 'v11-tr.png'
Write-Host 'done'