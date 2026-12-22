# Сборка «Свой ИИ» (MinGW x64, static).
#   .\build.ps1        ->  build\svoyai.exe        (Free: чат, Pro по ключу)
#   .\build.ps1 -Pro   ->  build\svoyai-pro.exe    (Pro: всё открыто, ключ не нужен)
param([switch]$Pro)
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $root

$gccdir = @(
    (Join-Path $root '..\pc-sweep\tools\mingw64\mingw64\bin'),
    (Join-Path $root '..\tools\mingw64\mingw64\bin'),
    (Join-Path $root '..\pc-sweep\tools\mingw32\bin'),
    (Join-Path $root '..\tools\mingw32\bin')
) | Where-Object { Test-Path (Join-Path $_ 'g++.exe') } | Select-Object -First 1
if (-not $gccdir) { Write-Host 'mingw g++.exe not found'; exit 1 }
$env:Path = "$gccdir;$env:Path"

# WinSweep-трюк: default-manifest.o конфликтует с нашим манифестом — переименовываем.
$dm = Join-Path $gccdir 'x86_64-w64-mingw32\lib\default-manifest.o'
if (Test-Path $dm) { Rename-Item -LiteralPath $dm -NewName 'default-manifest.o.bak' -Force }

New-Item -ItemType Directory -Force -Path "$root\build" | Out-Null

if (-not (Test-Path "$root\res\app.ico")) { & "$root\tools\make-icon.ps1" }

Write-Host 'resources (windres) ...'
& windres.exe -i res\app.rc -o build\app_res.o --include-dir=res -O coff
if ($LASTEXITCODE -ne 0) { Write-Host "windres exit $LASTEXITCODE"; exit $LASTEXITCODE }

$mainSrc = if ($Pro) { 'src\gui-pro.cpp' } else { 'src\gui.cpp' }   # Pro собирается из gui-pro.cpp (локальный исходник)
$srcs = @($mainSrc, 'build\app_res.o')
$outExe = if ($Pro) { 'build\svoyai-pro.exe' } else { 'build\svoyai.exe' }
$flags = @('-O2','-std=gnu++17','-static','-mwindows','-municode','-DUNICODE','-D_UNICODE',
           '-DWINVER=0x0A00','-D_WIN32_WINNT=0x0A00','-Wall','-Wno-unused-variable','-Wno-sign-compare',
           '-o', $outExe)
if ($Pro) { $flags += @('-D','SVoyAI_PRO') }
$libs = @('-lcomctl32','-lshell32','-lshlwapi','-luuid','-lole32','-ladvapi32','-lcomdlg32',
          '-lgdiplus','-ldwmapi','-luser32','-lgdi32','-luxtheme')

Write-Host 'compiling ...'
$cargs = ($flags -join ' ') + ' ' + (($srcs) -join ' ') + ' ' + ($libs -join ' ')
cmd /c "g++.exe $cargs > build\gcc_out.txt 2> build\gcc_err.txt"
if ($LASTEXITCODE -ne 0) {
    Write-Host "g++ exit $LASTEXITCODE"
    Get-Content "$root\build\gcc_err.txt" -Encoding UTF8 | Select-Object -First 80
    exit $LASTEXITCODE
}
Get-Content "$root\build\gcc_err.txt" -Encoding UTF8 | Select-Object -First 20

$exeName = Split-Path $outExe -Leaf
$exe = Join-Path "$root\build" $exeName
if (Test-Path $exe) {
    Write-Host ("{0}  {1} bytes" -f $exeName, (Get-Item $exe).Length)
} else { Write-Host 'no exe produced'; exit 1 }