# Один раз готовит локальный backend для «Свой ИИ»:
#   1) llama.cpp (Vulkan x64) -> llm\
#   2) модель Qwen2.5-7B Q4_K_M (2 части) -> llm\models\
# Повторный запуск пропускает уже скачанное.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $root

$llamaTag = 'b13368'
$zipUrl = "https://github.com/ggml-org/llama.cpp/releases/download/$llamaTag/llama-$llamaTag-bin-win-vulkan-x64.zip"
$base = 'https://huggingface.co/Qwen/Qwen2.5-7B-Instruct-GGUF/resolve/main'
$models = @(
    'qwen2.5-7b-instruct-q4_k_m-00001-of-00002.gguf',
    'qwen2.5-7b-instruct-q4_k_m-00002-of-00002.gguf'
)
$keep = @('llama-server.exe','llama-server-impl.dll','llama.dll','llama-common.dll',
          'ggml.dll','ggml-base.dll','ggml-vulkan.dll','libomp.dll','mtmd.dll',
          'ggml-rpc.dll','ggml-rpc-server.exe','llama-gguf-split.exe')

New-Item -ItemType Directory -Force -Path "$root\llm\models" | Out-Null

# --- 1) llama.cpp ---
if (-not (Test-Path "$root\llm\llama-server.exe")) {
    Write-Host 'скачиваю llama.cpp (Vulkan x64)...'
    $zip = "$root\llm\_llama.zip"
    curl.exe -sL --retry 3 -o $zip $zipUrl
    if ($LASTEXITCODE -ne 0) { throw "zip download failed" }
    Expand-Archive -Path $zip -DestinationPath "$root\llm\_extract" -Force
    Get-ChildItem "$root\llm\_extract" -Filter 'ggml-cpu-*.dll' | ForEach-Object { $keep += $_.Name }
    foreach ($f in $keep) {
        if (Test-Path "$root\llm\_extract\$f") { Copy-Item "$root\llm\_extract\$f" "$root\llm\$f" -Force }
    }
    Remove-Item "$root\llm\_extract" -Recurse -Force
    Remove-Item $zip -Force
    Write-Host 'llama.cpp готов.'
} else { Write-Host 'llama.cpp уже есть — пропускаю.' }

# --- 2) модель ---
foreach ($m in $models) {
    $dst = "$root\llm\models\$m"
    if (Test-Path $dst) { Write-Host "модель $m уже есть — пропускаю."; continue }
    Write-Host "скачиваю $m ..."
    curl.exe -sL --retry 3 -o $dst "$base/$m"
    if ($LASTEXITCODE -ne 0) { throw "model download failed: $m" }
    Write-Host ("ok: {0} ({1:N1} GB)" -f $m, ((Get-Item $dst).Length / 1GB))
}
Write-Host 'Готово. Запускайте build.ps1 и инсталлятор.'