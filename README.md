# SvoyAI — private AI assistant for Windows

Local AI assistant: chat and summaries on the **Qwen2.5-7B-Instruct (Q4_K_M)** model
via **llama.cpp** (Vulkan). Everything runs on the user's PC, no cloud.

This is product №3 from the market analysis (see chat of 22.12.2026): "local AI helper
without cloud" — people are tired of subscriptions; a one-time purchase + privacy = a selling point.

## Screenshots

**Chat** — a private conversation with the local model; the token and context counter sits at the bottom:

![Chat](screenshots/chat.png)

**Summary** — text summarization (a Pro feature):

![Summary](screenshots/summary.png)

**Settings** — model selection, server controls, license and the Pro purchase:

![Settings](screenshots/settings.png)

## What's inside
| Component | Description |
|---|---|
| `src/gui.cpp` | Win32 GUI (Unicode, C++17, GDI+): Chat / Summary / Settings tabs, dark theme, RU/EN toggle, freemium, license |
| `src/gui-pro.cpp` | Pro source (local only, gitignored): the same UI with the `SVoyAI_PRO` feature set (model picker, summary, custom models) |
| `llm/` | llama-server.exe (Vulkan x64, build b13368) + DLLs + `models/` |
| `res/` | app.rc, app.manifest, app.ico |
| `build.ps1` | MinGW x64 build → `build\svoyai.exe` (Free) / `svoyai-pro.exe` (Pro) |
| `setup/setup.iss` | Inno Setup installer → `setup\output\svoyai-setup-1.3.exe` |
| `tools/keygen.py` (+ `keygen.ps1` wrapper) | license key generator |
| `tools/keycheck.py` | key checker (same algorithm as gui.cpp) |
| `tools/make-icon.ps1` | icon generator |
| `setup-model.ps1` | downloads llama.cpp + models into `llm/` (for the dev machine) |

## Version — keep in sync (as agreed for WinSweep)
The version is changed in **all 4 places** at every release:
1. `src/gui.cpp` → `APP_VERSION`
2. `res/app.rc` → FILEVERSION/PRODUCTVERSION + FileVersion/ProductVersion
3. `res/app.manifest` → version
4. `setup/setup.iss` → MyAppVer (+ VersionInfo*); OutputBaseFilename picks it up automatically

Current: **1.3 (file 1.3.0.0)**.

## What's new in 1.3
- **Token counter + context usage** at the bottom of the Chat tab: input/output tokens and context used/free (from the server's exact `usage`).
- **Window scaling**: the layout now reflows when the window is resized, and scales with the screen DPI.
- **Robust server start**: the app checks free GPU memory and starts in CPU mode when the GPU is busy; kills zombie llama-server processes and retries; longer start timeout.
- Public source is **Free-only**; the Pro code lives in the local `gui-pro.cpp` (gitignored) for building the Pro version.

## Build and publish
```powershell
.\setup-model.ps1      # once: llama.cpp + models into llm\ (~5 GB)
.\build.ps1            # -> build\svoyai.exe  (Free)
.\build.ps1 -Pro       # -> build\svoyai-pro.exe  (Pro, from src\gui-pro.cpp)
& "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" setup\setup.iss
& "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" /DPro=1 setup\setup.iss
# -> setup\output\svoyai-setup-1.3.exe / svoyai-pro-setup-1.3.exe ; then copy the exe and installer to release\
```
The installer does NOT contain the model (Qwen2.5-7B ~4.4 GB) — it is downloaded from
the program on first run ("Download model" button, progress in the status bar). This keeps
the installer ~35 MB and gives an honest first-run experience.

## Sales model (freemium, one-time purchase)
**FREE** — chat with a local model. Free, unlimited. This is the funnel: the program is
shared, people "try" private AI.

**PRO — 500 ₽, one-time, no subscription.** Unlocks:
- text summaries (the main monetization feature);
- custom models (any GGUF — power users);
- priority updates.

Sales channels (in launch order):
1. **Your own site/landing page** + payment (YuKassa/Stripe) — key issued automatically.
2. **Gumroad / Payhip** — for the international market, key issuance out of the box.
3. Software marketplaces (where WinSweep and other products already live).
4. Built-in upsell: the "Summary" button without a key → purchase dialog (already in the GUI).

Key issuance process: `python tools/keygen.py -Count 100 -OutFile sold-keys.txt` →
keys in a file; after payment we send the key to the buyer (manually or automatically),
they activate it in "Settings". Keys are validated offline by a checksum (no server).

## Two versions for publishing (Free / Pro)

From one source, two builds are made with the `SVoyAI_PRO` compile flag:
- `build.ps1` → `svoyai.exe` — **Free**: chat; Pro is unlocked by a key.
- `build.ps1 -Pro` → `svoyai-pro.exe` — **Pro**: all features open immediately,
  **no key needed** (license buttons hidden, title "SvoyAI Pro").

Note: the public `gui.cpp` is Free-only (all `#ifdef SVoyAI_PRO` blocks stripped); the Pro
code is kept in the local `src/gui-pro.cpp` (gitignored) and used by `build.ps1 -Pro`.

Publishing:
- **Free → GitHub** (free): `release\free\` — svoyai.exe / svoyai-setup-1.3.exe.
- **Pro → DobroFile** (paid, 500 ₽): `release\pro\` — svoyai-pro.exe /
  svoyai-pro-setup-1.3.exe. The buyer gets everything open immediately, no key.

Installers: `ISCC setup.iss` (Free) and `ISCC /DPro=1 setup.iss` (Pro).

## Roadmap
- **1.1** — dark theme, RU/EN toggle. ✅
- **1.2** — robust server start, GPU-memory-aware CPU fallback, token counter. ✅
- **1.3** — window scaling/reflow, English public source, token + context counter. ✅
- **Next** — tool-supporting models (function calling), RAG on your own files.

## Technical notes
- The backend runs hidden: `llama-server.exe -m <model> --port 8765 -c 4096 -ngl 99 --jinja`;
  on missing/failed GPU — automatic fallback to CPU (`-ngl 0`). The app checks free GPU
  memory (nvidia-smi) and starts in CPU mode when the GPU is busy.
- The GUI talks to the server via the system `curl.exe`: the response is written to a temp
  file (`-o`), the program reads it as it grows and shows the stream (more reliable than
  piping stdout). While the model loads, the server replies 503 "Loading model" — the job
  waits and retries automatically.
- Split GGUF (2 parts of Q4_K_M) are loaded by passing the first part — llama.cpp picks up
  the second one itself.
- License key: `SVOY-XXXX-XXXX-XXXX-XXX`, alphabet without I/O/0/1, the checksum matches
  between `gui.cpp` and `keygen.ps1`.