# Обёртка над tools/keygen.py (алгоритм ключей — на Python; совпадает с src/gui.cpp).
# Использование: .\keygen.ps1 [-Count N] [-OutFile файл]
param([Parameter(ValueFromRemainingArguments = $true)]$Rest)
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
& python (Join-Path $root 'keygen.py') @Rest