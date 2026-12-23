// Свой ИИ — приватный ИИ-ассистент для Windows: чат и саммари
// на локальных моделях (llama.cpp + Qwen2.5-7B), без облака.
// Win32 GUI (Unicode), тёмная тема, owner-draw кнопки, RichEdit-чат, RU/EN.
//
// ВЕРСИЯ 1.1 — держать в синхроне с res/app.rc, res/app.manifest и
// setup/setup.iss (см. соглашение о нумерации версий).
//
// Сборка: MinGW x64, см. build.ps1. Backend: llm\ (llama-server.exe),
// модели в llm\models\. HTTP — через системный curl.exe (паттерн WinSweep).

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <winnls.h>
#include <commdlg.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <richedit.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>

#ifndef MSFTEDIT_CLASS
#define MSFTEDIT_CLASS L"RICHEDIT50W"
#endif
#ifndef EM_SETBKGNDCOLOR
#define EM_SETBKGNDCOLOR 0x0487
#endif

// Отключение визуальных стилей у отдельных контролов — убирает тонкие рамки-полоски.
// Загрузка через GetProcAddress (в MinGW libuxtheme может не экспортировать SetWindowThemeW).
typedef HRESULT(WINAPI* PFN_SetWindowTheme)(HWND, LPCWSTR, LPCWSTR);
static PFN_SetWindowTheme g_pSetWindowTheme = NULL;
static void NoTheme(HWND h) {
    if (!g_pSetWindowTheme) {
        HMODULE u = LoadLibraryW(L"uxtheme.dll");
        if (u) g_pSetWindowTheme = (PFN_SetWindowTheme)GetProcAddress(u, "SetWindowThemeW");
    }
    if (g_pSetWindowTheme) g_pSetWindowTheme(h, L"", L"");
}

// ------------------------------------------------------------------ constants

static const wchar_t* APP_NAME     = L"Свой ИИ";
static const wchar_t* APP_VERSION  = L"1.3";   // ← синхронно: app.rc / app.manifest / setup.iss
static const int       SERVER_PORT = 8765;

// TODO: заменить на страницу вашего магазина (Gumroad / Payhip / свой сайт).
static const wchar_t* BUY_URL   = L"https://svoyai.gumroad.com/l/svoyai-pro";
static const wchar_t* PRO_PRICE = L"500 ₽";

// Модель по умолчанию: Qwen2.5-7B-Instruct Q4_K_M (split GGUF, 2 части).
static const wchar_t* MODEL_FILE  = L"qwen2.5-7b-instruct-q4_k_m-00001-of-00002.gguf";
static const wchar_t* MODEL_FILE2 = L"qwen2.5-7b-instruct-q4_k_m-00002-of-00002.gguf";
static const wchar_t* MODEL_URL1 =
    L"https://huggingface.co/Qwen/Qwen2.5-7B-Instruct-GGUF/resolve/main/qwen2.5-7b-instruct-q4_k_m-00001-of-00002.gguf";
static const wchar_t* MODEL_URL2 =
    L"https://huggingface.co/Qwen/Qwen2.5-7B-Instruct-GGUF/resolve/main/qwen2.5-7b-instruct-q4_k_m-00002-of-00002.gguf";

// Лицензионные ключи: SVOY-XXXX-XXXX-XXXX-XXX (алфавит без I, O, 0, 1).
static const wchar_t* KEY_ALPHABET = L"ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
static const wchar_t* KEY_PREFIX   = L"SVOY";

// ------------------------------------------------------------------ palette

static const COLORREF C_BG      = RGB(23, 25, 30);    // фон окна
static const COLORREF C_PANEL   = RGB(31, 35, 41);    // неактивный сегмент / фон
static const COLORREF C_PANEL2  = RGB(38, 43, 50);    // secondary-кнопка
static const COLORREF C_HOVER   = RGB(48, 54, 62);    // hover
static const COLORREF C_EDIT    = RGB(30, 34, 40);    // фон поля ввода
static const COLORREF C_BORDER  = RGB(46, 51, 59);    // рамки
static const COLORREF C_ACCENT  = RGB(56, 182, 255);  // акцент
static const COLORREF C_ACCENTH = RGB(90, 196, 255);  // акцент hover
static const COLORREF C_TEXT    = RGB(232, 234, 237); // основной текст
static const COLORREF C_MUTED   = RGB(154, 160, 166); // вторичный текст
static const COLORREF C_WHITE   = RGB(250, 250, 252);

static HBRUSH gBrushBg = NULL, gBrushEdit = NULL;

// ------------------------------------------------------------------ language

static int gLang = 0;   // 0 = RU, 1 = EN
static const wchar_t* T(const wchar_t* ru, const wchar_t* en) {
    return gLang == 0 ? ru : en;
}

static const wchar_t* SYS_PROMPT_RU =
    L"Ты — «Свой ИИ», приватный ассистент, работающий целиком на компьютере "
    L"пользователя, без облака. Отвечай по-русски, ясно и по делу. "
    L"Если не уверен — честно скажи об этом.";
static const wchar_t* SYS_PROMPT_EN =
    L"You are \"Svoy AI\", a private assistant running entirely on the user's "
    L"computer, without the cloud. Answer in English, clearly and to the point. "
    L"If unsure — say so honestly.";
static const wchar_t* SUM_PROMPT_RU =
    L"Сделай краткое саммари текста пользователя: 3–6 главных тезисов списком "
    L"и одно предложение с выводом. Отвечай по-русски.";
static const wchar_t* SUM_PROMPT_EN =
    L"Summarize the user's text concisely: 3–6 main points as a list and one "
    L"concluding sentence. Answer in English.";
static const wchar_t* SYS_PROMPT() { return gLang == 0 ? SYS_PROMPT_RU : SYS_PROMPT_EN; }
static const wchar_t* SUM_PROMPT() { return gLang == 0 ? SUM_PROMPT_RU : SUM_PROMPT_EN; }

// ------------------------------------------------------------------ globals

static HWND gHMain, gHTitle, gHStatus;
static HWND gHChatLog, gHChatInput, gHChatSend, gHTokLabel;
static HWND gHSumIn, gHSumBtn, gHSumOut;
static HWND gHSrvStatus, gHModelState, gHLicStatus, gHAbout;
static HWND gHBtnDownload, gHBtnRestart, gHBtnBuy, gHBtnActivate, gHBtnRemoveKey;
static HWND gHModelHeading, gHTempLabel, gHCtxLabel, gHMaxTokLabel;
static HWND gHTempEdit, gHCtxEdit, gHMaxTokEdit, gHBtnApplyModel;
static HFONT gFont = NULL, gFontTitle = NULL;
static WNDPROC gOrigChatInput = NULL, gOrigBtnProc = NULL;
static ULONG_PTR gdiToken = 0;

static int  gTab = 0;              // 0 chat, 1 summary, 2 settings
static bool gPro = false;
static double gTemp = 0.7;         // температура сэмплирования (0..2)
static int    gCtx = 4096;         // размер контекста модели (токенов)
static int    gMaxTok = 1200;      // максимум токенов в ответе
static int    gTokIn = 0, gTokOut = 0;   // токены последнего запроса (вход/выход)
static std::wstring gModelSel;     // выбранная модель; пусто = авто-поиск
static bool gServerReady = false;
static bool gBusy = false;
static bool gDownloading = false;      // LLM model
static bool gNoModelShown = false;
static unsigned gJobSeq = 0;
static std::wstring gLastStatus;

static HANDLE gSrvProc = NULL;
static std::vector<std::pair<std::wstring, std::wstring>> gHistory;

#define WM_APP_STATUS    (WM_APP + 1)
#define WM_APP_CHUNK     (WM_APP + 2)
#define WM_APP_DONE      (WM_APP + 3)
#define WM_APP_NO_MODEL  (WM_APP + 4)
#define WM_APP_TOK       (WM_APP + 5)

enum { IDC_CHAT_SEND = 101, IDC_SUM_MAKE = 102,
       IDC_DOWNLOAD = 110, IDC_RESTART = 111, IDC_BUY = 112,
       IDC_ACTIVATE = 113, IDC_REMOVE_KEY = 114, IDC_APPLY_MODEL = 115,
       IDC_LANG = 130 };

// ------------------------------------------------------------------ owner-draw buttons

enum BtnKind { BK_PRIMARY, BK_SECONDARY, BK_SEGMENT, BK_LANG };
struct BtnInfo {
    BtnKind kind;
    std::wstring text;
    bool active;    // для сегментов
    bool hover, down, enabled;
    int tab;        // для сегментов
    HWND hwnd;
    int id;
};
static BtnInfo gBtns[16];
static int gBtnCount = 0;

static int AddBtn(BtnKind kind, const std::wstring& text, int tab = -1) {
    int i = gBtnCount++;
    gBtns[i].kind = kind; gBtns[i].text = text; gBtns[i].active = false;
    gBtns[i].hover = gBtns[i].down = false; gBtns[i].enabled = true; gBtns[i].tab = tab;
    gBtns[i].hwnd = NULL; gBtns[i].id = -1;
    return i;
}

static LRESULT CALLBACK BtnProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    BtnInfo* bi = (BtnInfo*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (bi && bi->enabled) {
        switch (m) {
        case WM_MOUSEMOVE:
            if (!bi->hover) {
                bi->hover = true;
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
                TrackMouseEvent(&tme);
                InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        case WM_MOUSELEAVE:
            bi->hover = false; InvalidateRect(h, NULL, FALSE); return 0;
        case WM_LBUTTONDOWN:
            bi->down = true; InvalidateRect(h, NULL, FALSE);
            break;   // пробрасываем: BUTTON входит в «нажатое» состояние -> WM_COMMAND на отпускании
        case WM_LBUTTONUP:
            bi->down = false; InvalidateRect(h, NULL, FALSE);
            break;
        }
    }
    return CallWindowProcW(gOrigBtnProc, h, m, w, l);
}

static double gScale = 1.0;                 // масштаб интерфейса (DPI/96)
static double gWinScale = 1.0;              // доп. масштаб под текущий размер окна
static double gWinScaleX = 1.0, gWinScaleY = 1.0;  // раздельные масштабы по осям (заполнение окна)
static int gBaseClientW = 0, gBaseClientH = 0;  // эталонная клиентская область (при создании)
static int S(int v) { return (int)(v * gScale * gWinScale + 0.5); }   // отмасштабировать координату
static int Sx(int v) { return (int)(v * gScale * gWinScaleX + 0.5); } // отмасштабировать по ширине
static int Sy(int v) { return (int)(v * gScale * gWinScaleY + 0.5); } // отмасштабировать по высоте

static void DrawButton(DRAWITEMSTRUCT* di, BtnInfo* bi) {
    HDC hdc = di->hDC;
    RECT r = di->rcItem;
    Gdiplus::Graphics g(hdc);
    Gdiplus::SolidBrush bg(Gdiplus::Color(255, GetRValue(C_BG), GetGValue(C_BG), GetBValue(C_BG)));
    Gdiplus::Rect bgRect(r.left, r.top, r.right - r.left, r.bottom - r.top);
    g.FillRectangle(&bg, bgRect);

    const int rad = 8;
    Gdiplus::GraphicsPath path;
    path.AddArc(r.left, r.top, rad * 2, rad * 2, 180, 90);
    path.AddArc(r.right - rad * 2, r.top, rad * 2, rad * 2, 270, 90);
    path.AddArc(r.right - rad * 2, r.bottom - rad * 2, rad * 2, rad * 2, 0, 90);
    path.AddArc(r.left, r.bottom - rad * 2, rad * 2, rad * 2, 90, 90);
    path.CloseFigure();

    COLORREF fill = C_PANEL, border = C_BORDER, text = C_MUTED;
    if (bi->kind == BK_SEGMENT) {
        if (bi->active) { fill = C_ACCENT; border = C_ACCENT; text = C_WHITE; }
        else if (bi->hover) { fill = C_HOVER; text = C_TEXT; }
        else { fill = C_PANEL; text = C_MUTED; }
    } else if (bi->kind == BK_PRIMARY) {
        fill = (bi->hover || bi->down) ? C_ACCENTH : C_ACCENT;
        border = fill; text = C_WHITE;
    } else {
        fill = (bi->hover || bi->down) ? C_HOVER : C_PANEL2;
        text = C_TEXT;
    }
    if (!bi->enabled) { fill = C_PANEL; text = C_MUTED; border = C_BORDER; }

    Gdiplus::SolidBrush fb(Gdiplus::Color(255, GetRValue(fill), GetGValue(fill), GetBValue(fill)));
    g.FillPath(&fb, &path);
    Gdiplus::Pen pen(Gdiplus::Color(255, GetRValue(border), GetGValue(border), GetBValue(border)), 1.0f);
    g.DrawPath(&pen, &path);

    Gdiplus::SolidBrush tb(Gdiplus::Color(255, GetRValue(text), GetGValue(text), GetBValue(text)));
    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::FontFamily ff(L"Segoe UI");
    float fs = ((bi->kind == BK_PRIMARY || bi->kind == BK_SEGMENT) ? 10.5f : 10.0f) * (float)(gScale * gWinScale);
    Gdiplus::Font font(&ff, fs, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    g.DrawString(bi->text.c_str(), -1, &font,
                 Gdiplus::RectF((Gdiplus::REAL)r.left, (Gdiplus::REAL)r.top,
                               (Gdiplus::REAL)(r.right - r.left), (Gdiplus::REAL)(r.bottom - r.top)),
                 &sf, &tb);
}

static HWND MakeBtn(HINSTANCE hi, int x, int y, int w, int h, int id, int btnIdx, BtnKind kind) {
    (void)kind;
    // Создаём скрытым, ставим USERDATA, потом показываем — чтобы WM_DRAWITEM
    // не сработал до установки USERDATA.
    HWND b = CreateWindowExW(0, L"BUTTON", L"",
                             WS_CHILD | BS_OWNERDRAW | WS_TABSTOP,
                             x, y, w, h, gHMain, (HMENU)(UINT_PTR)id, hi, NULL);
    WNDPROC orig = (WNDPROC)SetWindowLongPtrW(b, GWLP_WNDPROC, (LONG_PTR)BtnProc);
    if (!gOrigBtnProc) gOrigBtnProc = orig;
    SetWindowLongPtrW(b, GWLP_USERDATA, (LONG_PTR)&gBtns[btnIdx]);
    gBtns[btnIdx].hwnd = b;
    gBtns[btnIdx].id = id;
    ShowWindow(b, SW_SHOW);
    return b;
}

// ------------------------------------------------------------------ helpers

static std::string W2A(const std::wstring& s) {
    if (s.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0, NULL, NULL);
    std::string r(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &r[0], n, NULL, NULL);
    return r;
}
static std::wstring A2W(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0);
    std::wstring r(n, '\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &r[0], n);
    return r;
}

static std::wstring ExeDir() {
    wchar_t buf[MAX_PATH]; GetModuleFileNameW(NULL, buf, MAX_PATH);
    std::wstring p(buf);
    size_t q = p.find_last_of(L'\\');
    return q == std::wstring::npos ? p : p.substr(0, q);
}
// Папка llama: рядом с exe (установленная программа) либо в родительской (dev-сборка).
static std::wstring LlmDir() {
    std::wstring p = ExeDir() + L"\\llm";
    if (GetFileAttributesW(p.c_str()) != (DWORD)-1) return p;
    std::wstring p2 = ExeDir() + L"\\..\\llm";
    if (GetFileAttributesW(p2.c_str()) != (DWORD)-1) return p2;
    return p;
}
static std::wstring AppDataDir() {
    LPWSTR p = NULL;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, NULL, &p))) {
        std::wstring d(p); CoTaskMemFree(p);
        return d + L"\\SvoyAI";
    }
    return L".";
}
static void EnsureDir(const std::wstring& d) { CreateDirectoryW(d.c_str(), NULL); }
static bool FileExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    if (a == (DWORD)-1) return false;
    return !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static std::wstring Trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}
static std::wstring GB(long long bytes) {
    wchar_t num[32];
    swprintf(num, 32, L"%.1f", (double)bytes / 1073741824.0);
    return std::wstring(num) + (gLang == 0 ? L" ГБ" : L" GB");
}

static bool WriteFileBytes(const std::wstring& path, const std::string& data) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0; WriteFile(h, data.data(), (DWORD)data.size(), &n, NULL);
    CloseHandle(h);
    return n == data.size();
}
static bool ReadFileText(const std::wstring& path, std::wstring& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    std::string acc; char buf[8192]; DWORD n;
    while (ReadFile(h, buf, sizeof(buf), &n, NULL) && n) acc.append(buf, n);
    CloseHandle(h);
    out = A2W(acc);
    return true;
}
static std::wstring GetEditSelText(HWND h) {
    int len = GetWindowTextLengthW(h);
    if (len <= 0) return L"";
    // GetWindowTextW считает нуль-терминатор в своём счётчике: берём len+1
    // и отбрасываем терминальный NUL через resize.
    std::wstring s(len + 1, L'\0');
    GetWindowTextW(h, &s[0], len + 1);
    s.resize(len);
    return s;
}

// Отладочный лог в %APPDATA%\SvoyAI\debug.log.
static void DLog(const std::wstring& s) {
    std::wstring dir = AppDataDir();
    EnsureDir(dir);
    HANDLE h = CreateFileW((dir + L"\\debug.log").c_str(), FILE_APPEND_DATA,
                           FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    std::wstring line = s + L"\r\n";
    std::string b = W2A(line);
    DWORD n = 0; WriteFile(h, b.data(), (DWORD)b.size(), &n, NULL);
    CloseHandle(h);
}

// ------------------------------------------------------------------ language persistence

static double ParseNum(const std::wstring& s, const wchar_t* key, double def) {
    std::wstring k = key; size_t p = s.find(k + L"=");
    if (p == std::wstring::npos) return def;
    p += k.size() + 1;
    size_t e = s.find(L'\n', p); if (e == std::wstring::npos) e = s.size();
    return _wtof(s.substr(p, e - p).c_str());
}
static void SaveConfig() {
    EnsureDir(AppDataDir());
    std::wstring s = L"lang=" + std::to_wstring(gLang) + L"\n"
                   + L"temp=" + std::to_wstring(gTemp) + L"\n"
                   + L"ctx=" + std::to_wstring(gCtx) + L"\n"
                   + L"maxtok=" + std::to_wstring(gMaxTok) + L"\n"
                   + L"model=" + gModelSel + L"\n";
    WriteFileBytes(AppDataDir() + L"\\config.txt", W2A(s));
}
static void ClampModelParams() {
    if (gTemp < 0.0) gTemp = 0.0;
    if (gTemp > 2.0) gTemp = 2.0;
    if (gCtx < 512) gCtx = 512;
    if (gCtx > 65536) gCtx = 65536;
    if (gMaxTok < 1) gMaxTok = 1;
    if (gMaxTok > 8192) gMaxTok = 8192;
}
static void LoadConfig() {
    wchar_t loc[16] = L"ru-RU";
    GetUserDefaultLocaleName(loc, 16);
    gLang = (wcsncmp(loc, L"ru", 2) == 0) ? 0 : 1;
    gTemp = 0.7; gCtx = 4096; gMaxTok = 1200;
    std::wstring s;
    if (ReadFileText(AppDataDir() + L"\\config.txt", s)) {
        size_t p = s.find(L"lang=");
        if (p != std::wstring::npos && s.size() > p + 5 && (s[p + 5] == L'0' || s[p + 5] == L'1'))
            gLang = s[p + 5] - L'0';
        gTemp = ParseNum(s, L"temp", 0.7);
        gCtx = (int)ParseNum(s, L"ctx", 4096);
        gMaxTok = (int)ParseNum(s, L"maxtok", 1200);
        size_t mp = s.find(L"model=");
        if (mp != std::wstring::npos) {
            size_t ms = mp + 6;
            size_t me = s.find(L'\n', ms);
            if (me == std::wstring::npos) me = s.size();
            gModelSel = s.substr(ms, me - ms);
        }
    }
    ClampModelParams();
}

// ------------------------------------------------------------------ license

static int AlphaIdx(wchar_t c) {
    const wchar_t* p = wcschr(KEY_ALPHABET, c);
    return p ? (int)(p - KEY_ALPHABET) : -1;
}
// Алгоритм должен совпадать с tools/keygen.py.
static wchar_t KeyCheck(const std::wstring& body14) {
    unsigned h = 0;
    for (wchar_t c : body14) { int i = AlphaIdx(c); if (i < 0) i = 0; h = h * 31u + (unsigned)i; }
    h ^= 0x5BD1E995u; h *= 0x27D4EB2Du; h ^= (h >> 15);
    return KEY_ALPHABET[h & 31u];
}
static bool NormalizeKey(const std::wstring& in, std::wstring& out) {
    std::wstring k;
    for (wchar_t c : in) {
        if (c == L'-' || c == L' ' || c == L'\t') continue;
        k += (wchar_t)towupper(c);
    }
    if (k.size() != 19 || k.compare(0, 4, KEY_PREFIX) != 0) return false;
    for (size_t i = 4; i < 19; i++) if (AlphaIdx(k[i]) < 0) return false;
    out = k;
    return true;
}
static bool KeyValid(const std::wstring& k) {
    std::wstring body = k.substr(4, 15);
    return KeyCheck(body.substr(0, 14)) == body[14];
}
static void LoadLicense() {
    std::wstring s;
    gPro = false;
    if (ReadFileText(AppDataDir() + L"\\license.txt", s)) {
        std::wstring k;
        if (NormalizeKey(Trim(s), k) && KeyValid(k)) gPro = true;
    }
}
static void SaveLicense(const std::wstring& k) {
    EnsureDir(AppDataDir());
    WriteFileBytes(AppDataDir() + L"\\license.txt", W2A(k + L"\n"));
}

// ------------------------------------------------------------------ status / UI refresh

static void SetStatusText(const std::wstring& s) {
    gLastStatus = s;
    SetWindowTextW(gHStatus, s.c_str());
}
static void PostStatus(const std::wstring& s) {
    DLog(L"postStatus: " + s);
    std::wstring* copy = new std::wstring(s);
    PostMessageW(gHMain, WM_APP_STATUS, 0, (LPARAM)copy);
}

static std::wstring FindModelPath() {
    if (!gModelSel.empty() && FileExists(gModelSel)) return gModelSel;
    std::wstring dir = LlmDir() + L"\\models";
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*.gguf").c_str(), &fd);
    std::wstring first, split1;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring n = fd.cFileName;
            std::wstring low = n;
            for (auto& c : low) c = (wchar_t)towlower(c);
            if (low.find(L"-00001-of-") != std::wstring::npos) split1 = n;
            if (first.empty()) first = n;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (!split1.empty()) return dir + L"\\" + split1;
    if (!first.empty()) return dir + L"\\" + first;
    return L"";
}
static void RefreshModelState() {
    std::wstring m = FindModelPath();
    if (m.empty()) {
        SetWindowTextW(gHModelState, T(L"Модель: не найдена — нажмите «Скачать модель».",
                                       L"Model: not found — click \"Download model\"."));
        return;
    }
    size_t q = m.find_last_of(L'\\');
    std::wstring name = (q == std::wstring::npos) ? m : m.substr(q + 1);
    WIN32_FILE_ATTRIBUTE_DATA fd;
    long long sz = 0;
    if (GetFileAttributesExW(m.c_str(), GetFileExInfoStandard, &fd))
        sz = ((long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
    SetWindowTextW(gHModelState, (T(L"Модель: ", L"Model: ") + name + L" (" + GB(sz) + L")").c_str());
}
static void RefreshLicUi() {
    SetWindowTextW(gHLicStatus, gPro
        ? T(L"Лицензия: Pro активирована — саммари и свои модели доступны.",
            L"License: Pro activated — summary and custom models available.")
        : T(L"Лицензия: FREE — чат бесплатно; саммари и свои модели — в Pro.",
            L"License: FREE — chat is free; summary and custom models in Pro."));
}

static void UpdateTokLabel();   // fwd

// Перерисовка всех текстов при смене языка.
static void RefreshAllTexts() {
    const wchar_t* proTag = L"";
    SetWindowTextW(gHTitle, (std::wstring(APP_NAME) + proTag + L" v" + APP_VERSION).c_str());
    std::wstring title = std::wstring(APP_NAME) + proTag + L" v" + APP_VERSION +
                         T(L" — приватный ИИ-ассистент на вашем ПК",
                           L" — private AI assistant on your PC");
    SetWindowTextW(gHMain, title.c_str());

    // сегменты (gBtns[1..3]; gBtns[0] — кнопка языка)
    const wchar_t* tabsRU[] = { L"Чат", L"Саммари", L"Настройки" };
    const wchar_t* tabsEN[] = { L"Chat", L"Summary", L"Settings" };
    for (int i = 0; i < 3; i++) gBtns[i + 1].text = gLang == 0 ? tabsRU[i] : tabsEN[i];
    for (int i = 1; i <= 3; i++) InvalidateRect(gBtns[i].hwnd, NULL, FALSE);
    // язык (gBtns[0])
    gBtns[0].text = gLang == 0 ? L"EN" : L"RU";
    InvalidateRect(gBtns[0].hwnd, NULL, FALSE);

    // тексты всех кнопок
    gBtns[4].text  = gLang == 0 ? L"Отправить\n(Enter)" : L"Send\n(Enter)";
    gBtns[5].text  = gLang == 0 ? L"Сделать саммари (Pro)" : L"Make summary (Pro)";
    gBtns[6].text  = gLang == 0 ? L"Скачать модель (Qwen2.5-7B, ~4.4 ГБ)" : L"Download model (Qwen2.5-7B, ~4.4 GB)";
    gBtns[7].text  = gLang == 0 ? L"Перезапустить сервер" : L"Restart server";
    gBtns[8].text  = gLang == 0 ? std::wstring(L"Купить Pro — ") + PRO_PRICE : std::wstring(L"Buy Pro — ") + PRO_PRICE;
    gBtns[9].text  = gLang == 0 ? L"Активировать ключ" : L"Activate key";
    gBtns[10].text = gLang == 0 ? L"Удалить ключ" : L"Remove key";
    gBtns[11].text = gLang == 0 ? L"Сохранить настройки ИИ" : L"Save AI settings";
    for (int i = 4; i <= 11; i++) InvalidateRect(gBtns[i].hwnd, NULL, FALSE);

    SetWindowTextW(gHChatSend, gBtns[4].text.c_str());
    SetWindowTextW(gHSumBtn, gBtns[5].text.c_str());
    SetWindowTextW(gHBtnDownload, gBtns[6].text.c_str());
    SetWindowTextW(gHBtnRestart, gBtns[7].text.c_str());
    SetWindowTextW(gHBtnBuy, gBtns[8].text.c_str());
    SetWindowTextW(gHBtnActivate, gBtns[9].text.c_str());
    SetWindowTextW(gHBtnRemoveKey, gBtns[10].text.c_str());
    SetWindowTextW(gHBtnApplyModel, gBtns[11].text.c_str());

    // заголовок раздела + подписи полей параметров модели
    SetWindowTextW(gHModelHeading, gLang == 0 ? L"Настройки ИИ-модели" : L"AI model settings");
    SetWindowTextW(gHTempLabel,    gLang == 0 ? L"Температура:" : L"Temperature:");
    SetWindowTextW(gHCtxLabel,     gLang == 0 ? L"Контекст (токенов):" : L"Context (tokens):");
    SetWindowTextW(gHMaxTokLabel,  gLang == 0 ? L"Макс. токенов:" : L"Max tokens:");

    RefreshLicUi();
    RefreshModelState();

    std::wstring about = gLang == 0
        ? std::wstring(L"«Свой ИИ» v") + APP_VERSION + L" — приватный ИИ-ассистент.\n"
          L"Вся переписка и саммари остаются на вашем компьютере:\n"
          L"модель Qwen2.5-7B (Apache 2.0) работает через llama.cpp (MIT),\n"
          L"без облака и аккаунтов.\n"
          L"Free: чат.  Pro (" + std::wstring(PRO_PRICE) + L", разово): саммари,\n"
          L"свои модели, приоритетные обновления."
        : std::wstring(L"Svoy AI v") + APP_VERSION + L" — private AI assistant.\n"
          L"All chats and summaries stay on your computer:\n"
          L"Qwen2.5-7B (Apache 2.0) runs via llama.cpp (MIT),\n"
          L"without cloud or accounts.\n"
          L"Free: chat.  Pro (" + std::wstring(PRO_PRICE) + L", one-time): summary,\n"
          L"custom models, priority updates.";
    SetWindowTextW(gHAbout, about.c_str());

    SetStatusText(gLastStatus.empty() ? T(L"Готово.", L"Ready.") : gLastStatus);
    UpdateTokLabel();
}

// ------------------------------------------------------------------ modal text input (key activation)

static HWND gPromptEdit = NULL;
static std::wstring gPromptInit, gPromptResult;
static bool gPromptOk = false;
static bool gPromptClosed = false;

static LRESULT CALLBACK PromptProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE: {
        HINSTANCE hi = ((LPCREATESTRUCT)l)->hInstance;
        HWND prompt = CreateWindowExW(0, L"STATIC", gPromptInit.c_str(),
                                      WS_CHILD | WS_VISIBLE, 16, 14, 520, 40, h, NULL, hi, NULL);
        gPromptEdit = CreateWindowExW(0, L"EDIT", gPromptResult.c_str(),
                                      WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                      16, 60, 528, 26, h, NULL, hi, NULL);
        CreateWindowExW(0, L"BUTTON", T(L"Активировать", L"Activate"),
                        WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                        300, 100, 116, 30, h, (HMENU)IDOK, hi, NULL);
        CreateWindowExW(0, L"BUTTON", T(L"Отмена", L"Cancel"),
                        WS_CHILD | WS_VISIBLE,
                        428, 100, 116, 30, h, (HMENU)IDCANCEL, hi, NULL);
        SendMessageW(prompt, WM_SETFONT, (WPARAM)gFont, TRUE);
        SendMessageW(gPromptEdit, WM_SETFONT, (WPARAM)gFont, TRUE);
        SetFocus(gPromptEdit);
        return 0;
    }
    case WM_COMMAND:
        DLog(L"promptCmd: " + std::to_wstring((long)LOWORD(w)));
        if (LOWORD(w) == IDOK) {
            gPromptResult = GetEditSelText(gPromptEdit);
            gPromptOk = true;
            gPromptClosed = true;
            DestroyWindow(h);
        } else if (LOWORD(w) == IDCANCEL) {
            gPromptClosed = true;
            DestroyWindow(h);
        }
        return 0;
    case WM_CLOSE:
        gPromptClosed = true;
        DestroyWindow(h);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
// Модальный ввод строки. initial — начальный текст, результат записывается туда же.
static bool PromptText(HWND owner, const std::wstring& promptText, std::wstring& initial) {
    static bool clsDone = false;
    if (!clsDone) {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = PromptProc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"SvoyPrompt";
        RegisterClassExW(&wc);
        clsDone = true;
    }
    gPromptInit = promptText; gPromptResult = initial; gPromptOk = false; gPromptClosed = false;
    HINSTANCE hi = GetModuleHandleW(NULL);
    RECT rc; GetWindowRect(owner, &rc);
    int x = rc.left + ((rc.right - rc.left) - 560) / 2;
    int y = rc.top + ((rc.bottom - rc.top) - 160) / 2;
    HWND h = CreateWindowExW(WS_EX_DLGMODALFRAME, L"SvoyPrompt", T(L"Ключ активации Pro", L"Pro activation key"),
                             WS_POPUP | WS_CAPTION | WS_SYSMENU,
                             x, y, 560, 160, NULL, NULL, hi, NULL);
    EnableWindow(owner, FALSE);
    ShowWindow(h, SW_SHOW);
    SetForegroundWindow(h);
    SetActiveWindow(h);
    if (gPromptEdit) SetFocus(gPromptEdit);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        if (msg.message == WM_QUIT) break;
        // IsDialogMessage обязателен: без него Enter/Tab не превращаются в WM_COMMAND.
        if (!IsDialogMessageW(h, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (gPromptClosed) break;
    }
    EnableWindow(owner, TRUE);
    SetFocus(owner);
    if (gPromptOk) initial = gPromptResult;
    return gPromptOk;
}

static void ActivateKeyFlow(HWND h) {
    DLog(L"activateFlow: start");
    std::wstring cur;
    if (!PromptText(h, T(L"Введите ключ (формат SVOY-XXXX-XXXX-XXXX-XXX):",
                         L"Enter key (format SVOY-XXXX-XXXX-XXXX-XXX):"), cur)) {
        DLog(L"activateFlow: cancelled");
        return;
    }
    std::wstring k;
    if (!NormalizeKey(Trim(cur), k) || !KeyValid(k)) {
        std::wstring hex;
        for (wchar_t c : cur) { wchar_t b[8]; swprintf(b, 8, L"%04X ", (unsigned)c); hex += b; }
        DLog(L"activateFlow: bad key '" + cur + L"' hex=" + hex);
        MessageBoxW(h, T(L"Ключ не распознан. Проверьте формат и символы.",
                         L"Key not recognized. Check the format and characters."),
                    APP_NAME, MB_ICONWARNING);
        return;
    }
    SaveLicense(k); gPro = true; RefreshLicUi();
    DLog(L"activateFlow: ok " + k);
    MessageBoxW(h, T(L"Pro активирован. Спасибо за покупку!",
                      L"Pro activated. Thank you for your purchase!"),
                APP_NAME, MB_ICONINFORMATION);
}

// Апселл Pro для функций (саммари). Возвращает true, если теперь Pro.
static bool EnsurePro() {
    if (gPro) return true;
    std::wstring q = gLang == 0
        ? std::wstring(L"Эта функция доступна в Pro-версии.\n\n") +
          L"Цена: " + PRO_PRICE + L" — единоразовая покупка, без подписки.\n"
          L"Pro также даёт: свои модели (любой GGUF) и приоритетные обновления.\n\n"
          L"Активировать ключ сейчас?"
        : std::wstring(L"This feature is available in the Pro version.\n\n") +
          L"Price: " + PRO_PRICE + L" — one-time purchase, no subscription.\n"
          L"Pro also gives: custom models (any GGUF) and priority updates.\n\n"
          L"Activate a key now?";
    if (MessageBoxW(gHMain, q.c_str(), APP_NAME, MB_YESNO | MB_ICONQUESTION) == IDYES) {
        ActivateKeyFlow(gHMain);
        return gPro;
    }
    return false;
}

// ------------------------------------------------------------------ JSON helpers

static std::string JsonEscapeW(const std::wstring& s) {
    std::string u = W2A(s);
    std::string r;
    for (char c : u) {
        switch (c) {
        case '"':  r += "\\\""; break;
        case '\\': r += "\\\\"; break;
        case '\n': r += "\\n"; break;
        case '\r': r += "\\r"; break;
        case '\t': r += "\\t"; break;
        default:
            if ((unsigned char)c < 0x20) { char b[8]; snprintf(b, 8, "\\u%04x", c); r += b; }
            else r += c;
        }
    }
    return r;
}

static bool JsonGetString(const std::string& s, size_t qi, std::wstring& out) {
    if (qi >= s.size() || s[qi] != '"') return false;
    size_t i = qi + 1;
    std::string o;
    while (i < s.size()) {
        char c = s[i];
        if (c == '"') { out = A2W(o); return true; }
        if (c == '\\') {
            if (i + 1 >= s.size()) break;
            char e = s[i + 1]; i += 2;
            switch (e) {
            case 'n': o += '\n'; break;
            case 'r': o += '\r'; break;
            case 't': o += '\t'; break;
            case 'b': o += '\b'; break;
            case 'f': o += '\f'; break;
            case '"': o += '"'; break;
            case '\\': o += '\\'; break;
            case '/': o += '/'; break;
            case 'u': {
                if (i + 4 > s.size()) break;
                unsigned v = (unsigned)strtoul(s.substr(i, 4).c_str(), NULL, 16); i += 4;
                if (v >= 0xD800 && v <= 0xDBFF && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                    unsigned v2 = (unsigned)strtoul(s.substr(i + 2, 4).c_str(), NULL, 16); i += 6;
                    if (v2 >= 0xDC00 && v2 <= 0xDFFF) v = 0x10000 + ((v - 0xD800) << 10) + (v2 - 0xDC00);
                }
                if (v < 0x80) o += (char)v;
                else if (v < 0x800) { o += (char)(0xC0 | (v >> 6)); o += (char)(0x80 | (v & 0x3F)); }
                else if (v < 0x10000) { o += (char)(0xE0 | (v >> 12)); o += (char)(0x80 | ((v >> 6) & 0x3F)); o += (char)(0x80 | (v & 0x3F)); }
                else { o += (char)(0xF0 | (v >> 18)); o += (char)(0x80 | ((v >> 12) & 0x3F)); o += (char)(0x80 | ((v >> 6) & 0x3F)); o += (char)(0x80 | (v & 0x3F)); }
                break;
            }
            default: o += e;
            }
        } else { o += c; i++; }
    }
    return false;
}
static bool JsonFindContent(const std::string& s, std::wstring& out) {
    size_t p = 0;
    const std::string needle = "\"content\":\"";
    while ((p = s.find(needle, p)) != std::string::npos) {
        std::wstring v;
        if (JsonGetString(s, p + 10, v)) { out = v; return true; }
        p += needle.size();
    }
    return false;
}
static bool JsonFindError(const std::string& s, std::wstring& out) {
    size_t e = s.find("\"error\"");
    if (e == std::string::npos) return false;
    size_t m = s.find("\"message\":\"", e);
    if (m == std::string::npos) return false;
    return JsonGetString(s, m + 10, out);
}
// Извлечь usage из финального чанка (stream_options include_usage): вход/выход/всего токенов.
static bool JsonFindUsage(const std::string& s, int& promptTok, int& completionTok, int& totalTok) {
    size_t u = s.find("\"usage\"");
    if (u == std::string::npos) return false;
    auto findNum = [&](const char* key) -> int {
        std::string k = std::string("\"") + key + "\":";
        size_t p = s.find(k, u);
        if (p == std::string::npos) return -1;
        p += k.size();
        while (p < s.size() && (s[p] == ' ' || s[p] == '"')) p++;
        int v = 0;
        while (p < s.size() && s[p] >= '0' && s[p] <= '9') { v = v * 10 + (s[p] - '0'); p++; }
        return v;
    };
    promptTok = findNum("prompt_tokens");
    completionTok = findNum("completion_tokens");
    totalTok = findNum("total_tokens");
    return (promptTok >= 0 || completionTok >= 0 || totalTok >= 0);
}

// ------------------------------------------------------------------ completion jobs (chat/summary)

struct Job {
    unsigned id = 0;
    HWND target = NULL;
    bool append = true;
    std::string reqJson;
    std::wstring acc;
    size_t shown = 0;
    bool done = false, ok = false;
    std::wstring err;
    std::mutex m;
};
static Job* gActiveJob = NULL;

static std::wstring ResolveCurl() {
    wchar_t buf[MAX_PATH] = { 0 };
    if (SearchPathW(NULL, L"curl.exe", NULL, MAX_PATH, buf, NULL) && buf[0]) return buf;
    return L"curl.exe";
}

static std::string MakeRequest(const std::vector<std::pair<std::wstring, std::wstring>>& msgs) {
    std::string r = "{\"messages\":[";
    for (size_t i = 0; i < msgs.size(); i++) {
        if (i) r += ",";
        r += "{\"role\":\"" + JsonEscapeW(msgs[i].first) + "\",\"content\":\"" + JsonEscapeW(msgs[i].second) + "\"}";
    }
    char tb[32]; snprintf(tb, sizeof(tb), "%.2f", gTemp);
    r += "],\"stream\":true,\"temperature\":" + std::string(tb) +
         ",\"max_tokens\":" + std::to_string(gMaxTok) +
         ",\"stream_options\":{\"include_usage\":true}}";
    return r;
}

// Запуск с перехватом stdout (паттерн WinSweep: rd не наследуется, wr наследуется).
static bool RunCaptureWinSweep(const std::wstring& cmdline, std::wstring& out, DWORD msTimeout) {
    SECURITY_ATTRIBUTES sa = {}; sa.nLength = sizeof(sa); sa.bInheritHandle = TRUE;
    HANDLE rd = NULL, wr = NULL;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return false;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = {}; si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdOutput = wr; si.hStdError = wr; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    std::vector<wchar_t> cmd(cmdline.begin(), cmdline.end() + 1);
    if (!CreateProcessW(NULL, &cmd[0], NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(rd); CloseHandle(wr); return false;
    }
    CloseHandle(wr);
    std::string acc; char buf[4096]; DWORD n;
    while (ReadFile(rd, buf, sizeof(buf), &n, NULL) && n) acc.append(buf, n);
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, msTimeout);
    DWORD ec = 1; GetExitCodeProcess(pi.hProcess, &ec);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    out = A2W(acc);
    return ec == 0;
}

// curl пишет SSE-ответ в файл (-o), задача читает файл и показывает по мере роста.
// Это минует капризный stdout-канал (ERROR_BROKEN_PIPE) и сохраняет стриминг.
static void RunCurlStream(Job* j) {
    std::wstring reqPath = AppDataDir() + L"\\req.json";
    std::wstring outFile = AppDataDir() + L"\\resp.txt";
    WriteFileBytes(reqPath, j->reqJson);

    std::wstring url = L"http://127.0.0.1:" + std::to_wstring(SERVER_PORT) + L"/v1/chat/completions";
    std::wstring cmdline = L"\"" + ResolveCurl() + L"\" -s -N --max-time 600 -X POST \"" + url +
        L"\" -H \"Content-Type: application/json\" --data-binary \"@" + reqPath + L"\" -o \"" + outFile + L"\"";

    std::string pending;
    bool modelLoading = false;

    // Повтор: пока модель грузится сервер отвечает 503 "Loading model" — ждём и повторяем.
    for (int attempt = 0; attempt < 90; attempt++) {
        DeleteFileW(outFile.c_str());
        pending.clear();
        size_t filePos = 0;
        bool finished = false, errored = false;
        modelLoading = false;

        HANDLE hIn = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        HANDLE hOut = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        STARTUPINFOW si = { sizeof(si) };
        si.hStdInput = hIn; si.hStdOutput = hOut; si.hStdError = hOut;
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;

        PROCESS_INFORMATION pi = {};
        std::vector<wchar_t> cmd(cmdline.begin(), cmdline.end() + 1);
        if (attempt == 0) DLog(L"curlCmd: " + cmdline + L" reqJsonLen=" + std::to_wstring(j->reqJson.size()));
        if (!CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            j->err = T(L"не удалось запустить curl", L"failed to start curl");
            if (hIn) CloseHandle(hIn);
            if (hOut) CloseHandle(hOut);
            return;
        }
        CloseHandle(hIn); CloseHandle(hOut);

        auto PumpFile = [&](void) {
            HANDLE hf = CreateFileW(outFile.c_str(), GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    NULL, OPEN_EXISTING, 0, NULL);
            if (hf == INVALID_HANDLE_VALUE) return;
            LARGE_INTEGER sz = { {0} };
            if (GetFileSizeEx(hf, &sz) && sz.QuadPart > (LONGLONG)filePos) {
                LARGE_INTEGER np = { { (LONGLONG)filePos } };
                SetFilePointerEx(hf, np, NULL, FILE_BEGIN);
                char buf[8192]; DWORD n;
                while (ReadFile(hf, buf, sizeof(buf), &n, NULL) && n) { pending.append(buf, n); filePos += n; }
            }
            CloseHandle(hf);
            if (pending.find("Loading model") != std::string::npos ||
                pending.find("unavailable_error") != std::string::npos)
                modelLoading = true;
            size_t pos;
            while ((pos = pending.find('\n')) != std::string::npos) {
                std::string line = pending.substr(0, pos);
                pending.erase(0, pos + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.rfind("data:", 0) != 0) continue;
                std::string payload = line.substr(5);
                size_t q = payload.find_first_not_of(' ');
                if (q != std::string::npos) payload = payload.substr(q);
                if (payload.empty()) continue;
                if (payload == "[DONE]") { finished = true; break; }
                std::wstring delta;
                if (JsonFindContent(payload, delta)) {
                    std::lock_guard<std::mutex> lk(j->m);
                    j->acc += delta;
                    PostMessageW(gHMain, WM_APP_CHUNK, j->id, 0);
                } else if (!errored && payload.find("\"error\"") != std::string::npos) {
                    std::wstring emsg;
                    if (JsonFindError(payload, emsg)) { std::lock_guard<std::mutex> lk(j->m); j->err = emsg; errored = true; }
                }
                // финальный чанк содержит usage — извлечь точное число токенов
                int pt = -1, ct = -1, tt = -1;
                if (JsonFindUsage(payload, pt, ct, tt)) {
                    if (pt >= 0) gTokIn = pt;
                    if (ct >= 0) gTokOut = ct;
                    PostMessageW(gHMain, WM_APP_TOK, 0, 0);
                }
            }
        };

        while (!finished) {
            PumpFile();
            if (WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0) { PumpFile(); finished = true; break; }
            Sleep(120);
        }

        DWORD wait = WaitForSingleObject(pi.hProcess, 15000);
        if (wait == WAIT_TIMEOUT) TerminateProcess(pi.hProcess, 0);
        DWORD ec = 1;
        GetExitCodeProcess(pi.hProcess, &ec);
        CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
        DLog(L"curlEnd attempt=" + std::to_wstring(attempt) + L" ec=" + std::to_wstring(ec) +
             L" accLen=" + std::to_wstring(j->acc.size()) + L" loading=" + (modelLoading ? L"1" : L"0"));

        if (modelLoading && attempt < 89) { Sleep(1000); continue; }

        // Сырая JSON-ошибка (не SSE): если контента нет — пробуем достать сообщение из тела.
        if (j->acc.empty() && !errored) {
            std::wstring emsg;
            if (JsonFindError(pending, emsg)) { std::lock_guard<std::mutex> lk(j->m); j->err = emsg; }
        }
        break;
    }

    std::lock_guard<std::mutex> lk(j->m);
    if (j->acc.empty() && j->err.empty()) {
        j->err = T(L"пустой ответ модели.", L"empty model response.");
    } else {
        j->ok = j->err.empty();
    }
}

static void JobThread(Job* j) {
    RunCurlStream(j);
    j->done = true;
    PostMessageW(gHMain, WM_APP_DONE, j->id, 0);
}

static void StartJob(const std::vector<std::pair<std::wstring, std::wstring>>& msgs, HWND target, bool append) {
    Job* j = new Job;
    j->id = ++gJobSeq;
    j->target = target;
    j->append = append;
    j->reqJson = MakeRequest(msgs);
    gActiveJob = j;
    std::thread(JobThread, j).detach();
}

static void TrimHistory() {
    const size_t MAXMSG = 17;
    if (gHistory.size() > MAXMSG)
        gHistory.erase(gHistory.begin() + 1, gHistory.begin() + 1 + (gHistory.size() - MAXMSG));
    for (auto& msg : gHistory)
        if (msg.second.size() > 4000) msg.second = msg.second.substr(0, 4000);
}

// ------------------------------------------------------------------ RichEdit helpers

// Вставка в RichEdit: формат ставится в курсор ДО вставки и дополнительно
// покраска после — так каждая вставка получает единый цвет (без «утечки»
// голубого при потоковом выводе). EM_SETSEL — полные 32-битные позиции.
static void RichAppend(HWND h, const std::wstring& text, COLORREF color, bool bold = false) {
    if (text.empty()) return;
    CHARFORMAT2W cf = { sizeof(cf) };
    cf.dwMask = CFM_COLOR | CFM_BOLD | CFM_FACE | CFM_SIZE;
    cf.crTextColor = color;
    cf.dwEffects = bold ? CFE_BOLD : 0;
    lstrcpyn(cf.szFaceName, L"Segoe UI", LF_FACESIZE);
    cf.yHeight = (int)(10 * gScale) * 20;
    int len = GetWindowTextLengthW(h);
    SendMessageW(h, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    SendMessageW(h, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    SendMessageW(h, EM_REPLACESEL, FALSE, (LPARAM)text.c_str());
    SendMessageW(h, EM_SETSEL, (WPARAM)len, (LPARAM)(len + (int)text.size()));
    SendMessageW(h, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    SendMessageW(h, EM_SETSEL, (WPARAM)(len + (int)text.size()), (LPARAM)(len + (int)text.size()));
    SendMessageW(h, EM_SCROLLCARET, 0, 0);
}
static void RichClear(HWND h) { SetWindowTextW(h, L""); }

// ------------------------------------------------------------------ chat / summary handlers

static void OnChatSend() {
    std::wstring text = Trim(GetEditSelText(gHChatInput));
    DLog(L"chatSend len=" + std::to_wstring(text.size()));
    if (text.empty()) return;
    if (gBusy) { SetStatusText(T(L"Подождите — идёт другая задача.", L"Please wait — another task is running.")); return; }
    if (!gServerReady) {
        SetStatusText(gLang == 0
            ? L"Сервер ещё не готов — подождите или «Настройки» → «Перезапустить сервер»."
            : L"Server not ready — wait or Settings → Restart server.");
        return;
    }
    RichAppend(gHChatLog, T(L"Вы: ", L"You: "), C_MUTED, false);
    RichAppend(gHChatLog, text + L"\n\n", C_TEXT);
    SetWindowTextW(gHChatInput, L"");
    gHistory.push_back({ L"user", text });
    TrimHistory();
    EnableWindow(gHChatSend, FALSE);
    gBusy = true;
    SetStatusText(T(L"Думаю…", L"Thinking…"));
    StartJob(gHistory, gHChatLog, true);
}

static void OnSummaryMake() {
    DLog(L"summaryClick: pro=" + std::wstring(gPro ? L"1" : L"0"));
    std::wstring text = Trim(GetEditSelText(gHSumIn));
    if (text.empty()) {
        MessageBoxW(gHMain, T(L"Вставьте текст для саммари.", L"Paste text to summarize."),
                    APP_NAME, MB_ICONINFORMATION);
        return;
    }
    if (!EnsurePro()) return;
    if (gBusy) { SetStatusText(T(L"Подождите — идёт другая задача.", L"Please wait — another task is running.")); return; }
    if (!gServerReady) {
        SetStatusText(gLang == 0
            ? L"Сервер ещё не готов — подождите или «Настройки» → «Перезапустить сервер»."
            : L"Server not ready — wait or Settings → Restart server.");
        return;
    }
    RichClear(gHSumOut);
    EnableWindow(gHSumBtn, FALSE);
    gBusy = true;
    SetStatusText(T(L"Думаю…", L"Thinking…"));
    std::vector<std::pair<std::wstring, std::wstring>> msgs = { { L"system", SUM_PROMPT() }, { L"user", text } };
    StartJob(msgs, gHSumOut, false);
}

// ------------------------------------------------------------------ server management

static bool ServerHealthy() {
    std::wstring url = L"http://127.0.0.1:" + std::to_wstring(SERVER_PORT) + L"/health";
    std::wstring cmdline = L"\"" + ResolveCurl() + L"\" -s --max-time 3 \"" + url + L"\"";
    DLog(L"health: start");
    std::wstring body;
    bool ok = RunCaptureWinSweep(cmdline, body, 8000);
    DLog(L"health: done ok=" + std::wstring(ok ? L"1" : L"0"));
    return ok && !body.empty();
}

static bool StartLlamaServer(int ngl) {
    std::wstring srv = LlmDir() + L"\\llama-server.exe";
    std::wstring model = FindModelPath();
    if (!FileExists(srv) || model.empty()) return false;

    std::wstring cmdline = L"\"" + srv + L"\" -m \"" + model + L"\" --host 127.0.0.1 --port " +
        std::to_wstring(SERVER_PORT) + L" -c " + std::to_wstring(gCtx) + L" -ngl " + std::to_wstring(ngl) + L" --jinja";

    STARTUPINFOW si = { sizeof(si) };
    si.hStdInput  = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    // писать вывод сервера в лог (видно ошибки запуска)
    std::wstring logPath = AppDataDir() + L"\\llama-server.log";
    si.hStdOutput = CreateFileW(logPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, CREATE_ALWAYS, 0, NULL);
    si.hStdError  = si.hStdOutput;
    si.dwFlags |= STARTF_USESTDHANDLES;

    PROCESS_INFORMATION pi = {};
    std::vector<wchar_t> cmd(cmdline.begin(), cmdline.end() + 1);
    if (!CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) return false;
    if (gSrvProc) { TerminateProcess(gSrvProc, 0); CloseHandle(gSrvProc); }
    gSrvProc = pi.hProcess;
    CloseHandle(pi.hThread);
    CloseHandle(si.hStdInput); CloseHandle(si.hStdOutput);

    for (int t = 0; t < 220; t++) {
        Sleep(1000);
        if (ServerHealthy()) return true;
        if (WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0) return false;
    }
    return false;
}

// Убить все процесс llama-server.exe — освобождает порт 8765 и GPU-память
// от «зомби»-сервера (например, если предыдущий экземпляр не завершился).
static void KillLlamaServers() {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe = { sizeof(pe) };
    int killed = 0;
    if (Process32FirstW(hSnap, &pe)) {
        do {
            if (wcscmp(pe.szExeFile, L"llama-server.exe") == 0) {
                HANDLE hp = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (hp) { TerminateProcess(hp, 0); CloseHandle(hp); killed++; }
            }
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);
    if (killed) { DLog(L"server: killed " + std::to_wstring(killed) + L" zombie llama-server"); Sleep(600); }
}

// Свободная видеопамять GPU в МБ через nvidia-smi. Возвращает -1, если не определить.
static int GetFreeGpuMemoryMB() {
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE rd = NULL, wr = NULL;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return -1;
    STARTUPINFOW si = { sizeof(si) };
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdOutput = wr; si.hStdError = wr;
    PROCESS_INFORMATION pi = {};
    std::wstring cmd = L"nvidia-smi --query-gpu=memory.free --format=csv,noheader,nounits";
    std::vector<wchar_t> c(cmd.begin(), cmd.end() + 1);
    if (!CreateProcessW(NULL, &c[0], NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(rd); CloseHandle(wr); return -1;
    }
    CloseHandle(wr);
    char buf[64] = { 0 };
    DWORD got = 0;
    ReadFile(rd, buf, sizeof(buf) - 1, &got, NULL);
    WaitForSingleObject(pi.hProcess, 3000);
    CloseHandle(pi.hProcess); CloseHandle(rd);
    if (got == 0) return -1;
    return atoi(buf);
}

static void ServerThread() {
    DLog(L"server: thread start");
    if (ServerHealthy()) {
        gServerReady = true;
        PostStatus(T(L"Сервер уже запущен (другой экземпляр). Готов к работе.",
                      L"Server already running (another instance). Ready."));
        return;
    }
    std::wstring srv = LlmDir() + L"\\llama-server.exe";
    if (!FileExists(srv)) {
        DLog(L"server: no llama-server.exe");
        PostStatus(T(L"llama-server.exe не найден в папке llm — переустановите программу.",
                      L"llama-server.exe not found in llm folder — reinstall the program."));
        return;
    }
    if (FindModelPath().empty()) {
        DLog(L"server: no model");
        PostStatus(T(L"Модель не найдена. Откройте «Настройки» → «Скачать модель».",
                      L"Model not found. Open Settings → Download model."));
        PostMessageW(gHMain, WM_APP_NO_MODEL, 0, 0);
        return;
    }
    KillLlamaServers();   // освободить порт и GPU-память от зомби
    int freeGpu = GetFreeGpuMemoryMB();
    DLog(L"server: free GPU mem " + std::to_wstring(freeGpu) + L" MB");
    bool lowGpu = (freeGpu >= 0 && freeGpu < 5000);   // видеопамяти мало — сразу CPU

    if (!lowGpu) {
        PostStatus(T(L"Запускаю сервер (GPU-режим)…", L"Starting server (GPU mode)…"));
        if (StartLlamaServer(99)) {
            DLog(L"server: ready ngl=99");
            gServerReady = true;
            PostStatus(T(L"Сервер готов. Можно задавать вопросы — всё считается на вашем ПК.",
                          L"Server ready. Ask away — everything runs on your PC."));
            return;
        }
        PostStatus(T(L"GPU-режим не завёлся — пробую CPU-режим (может быть медленнее)…",
                      L"GPU mode failed — trying CPU mode (may be slower)…"));
    } else {
        PostStatus(T(L"Видеопамять занята другими программами — запускаю сервер (CPU-режим)…",
                      L"GPU memory busy — starting server (CPU mode)…"));
    }

    // CPU-режим с повторной попыткой
    for (int round = 1; round <= 2; round++) {
        DLog(L"server: CPU round " + std::to_wstring(round));
        if (StartLlamaServer(0)) {
            DLog(L"server: ready ngl=0");
            gServerReady = true;
            PostStatus(T(L"Сервер готов (CPU-режим).", L"Server ready (CPU mode)."));
            return;
        }
        if (round == 1) { KillLlamaServers(); Sleep(800); }
    }
    DLog(L"server: all attempts failed");
    PostStatus(T(L"Сервер не запустился. Проверьте свободную память и перезапустите из «Настроек».",
                  L"Server did not start. Check free memory and restart from Settings."));
}

// ------------------------------------------------------------------ LLM model download

static void DownloadThread() {
    std::wstring dir = LlmDir() + L"\\models";
    EnsureDir(dir);
    gDownloading = true;
    SetTimer(gHMain, 1, 300, NULL);

    std::wstring p1 = dir + L"\\" + MODEL_FILE;
    std::wstring p2 = dir + L"\\" + MODEL_FILE2;
    std::wstring curl = ResolveCurl();

    auto dl = [&](const std::wstring& url, const std::wstring& out) -> bool {
        std::wstring cmdline = L"\"" + curl + L"\" -L --retry 3 -o \"" + out + L"\" \"" + url + L"\"";
        std::wstring discard;
        return RunCaptureWinSweep(cmdline, discard, 1800000) && FileExists(out);
    };

    bool ok = dl(MODEL_URL1, p1);
    if (ok) ok = dl(MODEL_URL2, p2);
    gDownloading = false;
    KillTimer(gHMain, 1);

    if (!ok) {
        PostStatus(T(L"Скачивание модели не удалось — проверьте интернет и повторите.",
                      L"Model download failed — check your internet and retry."));
        return;
    }
    PostStatus(T(L"Модель готова. Запускаю сервер…", L"Model ready. Starting server…"));
    RefreshModelState();
    std::thread(ServerThread).detach();
}

// ------------------------------------------------------------------ tabs layout

static void Place(HWND h, int x, int y, int w, int ht, bool show) {
    SetWindowPos(h, NULL, Sx(x), Sy(y), Sx(w), Sy(ht), SWP_NOZORDER | (show ? SWP_SHOWWINDOW : 0));
    if (!show) ShowWindow(h, SW_HIDE);
}
static void LayoutTab() {
    bool chat = gTab == 0, sum = gTab == 1, set = gTab == 2;
    // сегменты-кнопки (вкладки): gBtns[1..3]
    for (int i = 0; i < 3; i++) {
        gBtns[i + 1].active = (i == gTab);
        HWND hb = GetDlgItem(gHMain, 200 + i);
        if (hb) InvalidateRect(hb, NULL, FALSE);
    }
    // чат
    Place(gHChatLog,   16, 100, 932, 520, chat);
    Place(gHChatInput, 16, 632, 744, 76, chat);
    Place(gHChatSend,  772, 632, 176, 76, chat);
    Place(gHTokLabel,  16, 712, 932, 16, chat);
    // саммари
    Place(gHSumIn,     16, 100, 932, 300, sum);
    Place(gHSumBtn,    16, 412, 260, 36, sum);
    Place(gHSumOut,    16, 460, 932, 260, sum);
    // настройки
    Place(gHSrvStatus,   24, 104, 900, 22, set);
    Place(gHModelState,  24, 130, 900, 22, set);
    Place(gHLicStatus,   24, 156, 900, 22, set);
    // параметры ИИ-модели
    Place(gHModelHeading, 24, 186, 600, 20, set);
    int moOff = gPro ? 34 : 0;   // Pro: строка выбора модели над параметрами
    Place(gHTempLabel,    24, 216 + moOff, 180, 22, set);
    Place(gHTempEdit,    210, 214 + moOff, 90, 24, set);
    Place(gHCtxLabel,     24, 248 + moOff, 180, 22, set);
    Place(gHCtxEdit,     210, 246 + moOff, 90, 24, set);
    Place(gHMaxTokLabel,  24, 280 + moOff, 180, 22, set);
    Place(gHMaxTokEdit,   210, 278 + moOff, 90, 24, set);
    Place(gHBtnApplyModel, 24, 314 + moOff, 320, 34, set);
    Place(gHBtnDownload, 24, 360 + moOff, 420, 34, set);
    Place(gHBtnRestart,  24, 398 + moOff, 420, 34, set);
    Place(gHBtnBuy,       24, 436, 420, 34, set);
    // кнопки ключа убраны по просьбе пользователя
    Place(gHBtnActivate,  24, 474, 420, 34, false);
    Place(gHBtnRemoveKey, 24, 512, 420, 34, false);
    Place(gHAbout,       24, 480, 900, 156, set);
}

// Разместить весь интерфейс под текущий размер окна: заголовок, язык, вкладки,
// статус-бар и элементы активной вкладки. Вызывается при создании и при WM_SIZE.
static void LayoutAll() {
    if (gHTitle) SetWindowPos(gHTitle, NULL, Sx(16), Sy(12), Sx(500), Sy(30), SWP_NOZORDER);
    HWND hLang = GetDlgItem(gHMain, IDC_LANG);
    if (hLang) SetWindowPos(hLang, NULL, Sx(884), Sy(12), Sx(76), Sy(30), SWP_NOZORDER);
    for (int i = 0; i < 3; i++) {
        HWND hb = GetDlgItem(gHMain, 200 + i);
        if (hb) SetWindowPos(hb, NULL, Sx(16 + i * 158), Sy(56), Sx(150), Sy(34), SWP_NOZORDER);
    }
    if (gHStatus) SetWindowPos(gHStatus, NULL, Sx(8), Sy(728), Sx(948), Sy(26), SWP_NOZORDER);
    LayoutTab();
}

// ------------------------------------------------------------------ chat input subclass (Enter = отправить)

static LRESULT CALLBACK ChatInputProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN) DLog(L"chatInput keydown w=" + std::to_wstring((int)w));
    if (m == WM_KEYDOWN && w == VK_RETURN && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        DLog(L"chatInput ENTER -> send");
        PostMessageW(gHMain, WM_COMMAND, IDC_CHAT_SEND, (LPARAM)gHChatInput);
        return 0;
    }
    return CallWindowProcW(gOrigChatInput, h, m, w, l);
}

// ------------------------------------------------------------------ rounded edit borders (parent paint)

static void DrawEditBorder(HDC hdc, HWND hEdit) {
    if (!hEdit || !IsWindowVisible(hEdit)) return;
    RECT r; GetWindowRect(hEdit, &r);
    ScreenToClient(gHMain, (LPPOINT)&r);
    r.left -= 1; r.top -= 1; r.right += 1; r.bottom += 1;
    const int rad = 6;
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath path;
    path.AddArc(r.left, r.top, rad * 2, rad * 2, 180, 90);
    path.AddArc(r.right - rad * 2, r.top, rad * 2, rad * 2, 270, 90);
    path.AddArc(r.right - rad * 2, r.bottom - rad * 2, rad * 2, rad * 2, 0, 90);
    path.AddArc(r.left, r.bottom - rad * 2, rad * 2, rad * 2, 90, 90);
    path.CloseFigure();
    Gdiplus::Pen pen(Gdiplus::Color(255, GetRValue(C_BORDER), GetGValue(C_BORDER), GetBValue(C_BORDER)), 1.0f);
    g.DrawPath(&pen, &path);
}

// ------------------------------------------------------------------ main window

// Обновить метку счётчика токенов и контекста (занято/свободно).
static void UpdateTokLabel() {
    if (!gHTokLabel) return;
    int total = gTokIn + gTokOut;
    int used = gTokIn + gTokOut;          // токены в контексте (вход + выход)
    int freeCtx = gCtx - used;
    if (freeCtx < 0) freeCtx = 0;
    std::wstring s;
    if (gLang == 0) {
        s = L"Токены: " + std::to_wstring(total) +
            L"  (вход " + std::to_wstring(gTokIn) + L" / выход " + std::to_wstring(gTokOut) + L")"
            L"    Контекст: занято " + std::to_wstring(used) +
            L" / свободно " + std::to_wstring(freeCtx) + L" из " + std::to_wstring(gCtx);
    } else {
        s = L"Tokens: " + std::to_wstring(total) +
            L"  (in " + std::to_wstring(gTokIn) + L" / out " + std::to_wstring(gTokOut) + L")"
            L"    Context: used " + std::to_wstring(used) +
            L" / free " + std::to_wstring(freeCtx) + L" of " + std::to_wstring(gCtx);
    }
    SetWindowTextW(gHTokLabel, s.c_str());
}

// Пересоздание шрифтов под текущий масштаб окна + переприсвоение всем элементам.
static BOOL WINAPI RescaleFontChild(HWND h, LPARAM) {
    wchar_t cls[64]; GetClassNameW(h, cls, 64);
    if (wcscmp(cls, L"ScrollBar") == 0) return TRUE;   // полосами прокрутки шрифт не нужен
    SendMessageW(h, WM_SETFONT, (WPARAM)gFont, TRUE);
    return TRUE;
}
static void RescaleFonts() {
    if (gFont) { DeleteObject(gFont); gFont = NULL; }
    if (gFontTitle) { DeleteObject(gFontTitle); gFontTitle = NULL; }
    double fs = gScale * gWinScale;
    gFont = CreateFontW((int)(-13 * fs + 0.5), 0, 0, 0, 0, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    gFontTitle = CreateFontW((int)(-19 * fs + 0.5), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    if (gHMain) EnumChildWindows(gHMain, RescaleFontChild, 0);
    if (gHTitle) SendMessageW(gHTitle, WM_SETFONT, (WPARAM)gFontTitle, TRUE);
    if (gHMain) InvalidateRect(gHMain, NULL, TRUE);
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE: {
        gHMain = h;
        HINSTANCE hi = ((LPCREATESTRUCT)l)->hInstance;

        INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_TAB_CLASSES };
        InitCommonControlsEx(&icc);

        Gdiplus::GdiplusStartupInput gpsi;
        Gdiplus::Status gst = Gdiplus::GdiplusStartup(&gdiToken, &gpsi, NULL);
        DLog(L"gdip startup status=" + std::to_wstring((int)gst));

        gBrushBg = CreateSolidBrush(C_BG);
        gBrushEdit = CreateSolidBrush(C_EDIT);

        gFont = CreateFontW((int)(-13 * gScale), 0, 0, 0, 0, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        gFontTitle = CreateFontW((int)(-19 * gScale), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

        // тёмный заголовок окна
        {
            BOOL dark = TRUE;
            if (FAILED(DwmSetWindowAttribute(h, 20, &dark, sizeof(dark))))
                DwmSetWindowAttribute(h, 19, &dark, sizeof(dark));
        }

        // верх: название + переключатель языка
        gHTitle = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                  S(16), S(12), S(500), S(30), h, NULL, hi, NULL);
        SendMessageW(gHTitle, WM_SETFONT, (WPARAM)gFontTitle, TRUE);

        int biLang = AddBtn(BK_LANG, L"EN");
        HWND hLang = MakeBtn(hi, S(884), S(12), S(76), S(30), IDC_LANG, biLang, BK_LANG);

        // сегменты-вкладки
        const wchar_t* tabsRU[] = { L"Чат", L"Саммари", L"Настройки" };
        const wchar_t* tabsEN[] = { L"Chat", L"Summary", L"Settings" };
        for (int i = 0; i < 3; i++) {
            int idx = AddBtn(BK_SEGMENT, gLang == 0 ? tabsRU[i] : tabsEN[i], i);
            MakeBtn(hi, S(16 + i * 158), S(56), S(150), S(34), 200 + i, idx, BK_SEGMENT);
        }

        // статус-бар
        gHStatus = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE,
                                   S(8), S(728), S(948), S(26), h, NULL, hi, NULL);
        SendMessageW(gHStatus, WM_SETFONT, (WPARAM)gFont, TRUE);

        // --- вкладка «Чат»
        LoadLibraryW(L"msftedit.dll");
        gHChatLog = CreateWindowExW(0, MSFTEDIT_CLASS, L"",
            WS_CHILD | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL |
            WS_VSCROLL | ES_DISABLENOSCROLL,
            16, 100, 932, 520, h, NULL, hi, NULL);
        SendMessageW(gHChatLog, EM_SETBKGNDCOLOR, 0, (LPARAM)C_EDIT);
        SendMessageW(gHChatLog, WM_SETFONT, (WPARAM)gFont, TRUE);   // кириллица по умолчанию
        gHChatInput = CreateWindowExW(0, L"EDIT", L"",
            WS_CHILD | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP,
            16, 632, 744, 80, h, NULL, hi, NULL);
        SendMessageW(gHChatInput, WM_SETFONT, (WPARAM)gFont, TRUE);
        NoTheme(gHChatInput);
        gOrigChatInput = (WNDPROC)SetWindowLongPtrW(gHChatInput, GWLP_WNDPROC, (LONG_PTR)ChatInputProc);
        int biSend = AddBtn(BK_PRIMARY, L"Отправить\n(Enter)");
        gHChatSend = MakeBtn(hi, 772, 632, 176, 80, IDC_CHAT_SEND, biSend, BK_PRIMARY);
        // счётчик токенов и контекста (внизу вкладки «Чат»)
        gHTokLabel = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | SS_CENTERIMAGE,
                                     16, 716, 932, 16, h, NULL, hi, NULL);
        SendMessageW(gHTokLabel, WM_SETFONT, (WPARAM)gFont, TRUE);

        // --- вкладка «Саммари»
        gHSumIn = CreateWindowExW(0, L"EDIT", L"",
            WS_CHILD | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_TABSTOP,
            16, 100, 932, 300, h, NULL, hi, NULL);
        SendMessageW(gHSumIn, WM_SETFONT, (WPARAM)gFont, TRUE);
        NoTheme(gHSumIn);
        int biSum = AddBtn(BK_PRIMARY, L"Сделать саммари (Pro)");
        gHSumBtn = MakeBtn(hi, 16, 412, 260, 36, IDC_SUM_MAKE, biSum, BK_PRIMARY);
        gHSumOut = CreateWindowExW(0, L"EDIT", L"",
            WS_CHILD | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL |
            WS_VSCROLL | WS_TABSTOP,
            16, 460, 932, 260, h, NULL, hi, NULL);
        SendMessageW(gHSumOut, WM_SETFONT, (WPARAM)gFont, TRUE);
        NoTheme(gHSumOut);

        // --- вкладка «Настройки»
        gHSrvStatus = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 24, 104, 900, 22, h, NULL, hi, NULL);
        gHModelState = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 24, 130, 900, 22, h, NULL, hi, NULL);
        gHLicStatus = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 24, 156, 900, 22, h, NULL, hi, NULL);
        SendMessageW(gHSrvStatus, WM_SETFONT, (WPARAM)gFont, TRUE);
        SendMessageW(gHModelState, WM_SETFONT, (WPARAM)gFont, TRUE);
        SendMessageW(gHLicStatus, WM_SETFONT, (WPARAM)gFont, TRUE);

        // настройки ИИ-модели: температура, контекст, максимум токенов
        gHModelHeading = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 24, 186, 600, 20, h, NULL, hi, NULL);
        SendMessageW(gHModelHeading, WM_SETFONT, (WPARAM)gFont, TRUE);
        gHTempLabel = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 24, 216, 180, 22, h, NULL, hi, NULL);
        gHCtxLabel  = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 24, 248, 180, 22, h, NULL, hi, NULL);
        gHMaxTokLabel = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 24, 280, 180, 22, h, NULL, hi, NULL);
        SendMessageW(gHTempLabel, WM_SETFONT, (WPARAM)gFont, TRUE);
        SendMessageW(gHCtxLabel, WM_SETFONT, (WPARAM)gFont, TRUE);
        SendMessageW(gHMaxTokLabel, WM_SETFONT, (WPARAM)gFont, TRUE);
        gHTempEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL | WS_TABSTOP, 210, 214, 90, 24, h, NULL, hi, NULL);
        gHCtxEdit  = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL | WS_TABSTOP, 210, 246, 90, 24, h, NULL, hi, NULL);
        gHMaxTokEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL | WS_TABSTOP, 210, 278, 90, 24, h, NULL, hi, NULL);
        SendMessageW(gHTempEdit, WM_SETFONT, (WPARAM)gFont, TRUE);
        SendMessageW(gHCtxEdit, WM_SETFONT, (WPARAM)gFont, TRUE);
        SendMessageW(gHMaxTokEdit, WM_SETFONT, (WPARAM)gFont, TRUE);
        NoTheme(gHTempEdit);
        NoTheme(gHCtxEdit);
        NoTheme(gHMaxTokEdit);

        int biDl = AddBtn(BK_SECONDARY, L"Скачать модель (Qwen2.5-7B, ~4.4 ГБ)");
        gHBtnDownload = MakeBtn(hi, 24, 360, 420, 34, IDC_DOWNLOAD, biDl, BK_SECONDARY);
        int biRestart = AddBtn(BK_SECONDARY, L"Перезапустить сервер");
        gHBtnRestart = MakeBtn(hi, 24, 398, 420, 34, IDC_RESTART, biRestart, BK_SECONDARY);
        int biBuy = AddBtn(BK_PRIMARY, L"Купить Pro — " + std::wstring(PRO_PRICE));
        gHBtnBuy = MakeBtn(hi, 24, 436, 420, 34, IDC_BUY, biBuy, BK_PRIMARY);
        int biActivate = AddBtn(BK_SECONDARY, L"Активировать ключ");
        gHBtnActivate = MakeBtn(hi, 24, 474, 420, 34, IDC_ACTIVATE, biActivate, BK_SECONDARY);
        int biRemove = AddBtn(BK_SECONDARY, L"Удалить ключ");
        gHBtnRemoveKey = MakeBtn(hi, 24, 512, 420, 34, IDC_REMOVE_KEY, biRemove, BK_SECONDARY);
        int biApply = AddBtn(BK_PRIMARY, L"Сохранить настройки ИИ");
        gHBtnApplyModel = MakeBtn(hi, 24, 314, 320, 34, IDC_APPLY_MODEL, biApply, BK_PRIMARY);
        gHAbout = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 24, 556, 900, 156, h, NULL, hi, NULL);
        SendMessageW(gHAbout, WM_SETFONT, (WPARAM)gFont, TRUE);

        EnsureDir(AppDataDir());
        LoadConfig();
        // показать сохранённые параметры модели в полях
        { char b[32]; snprintf(b, sizeof(b), "%.2f", gTemp); SetWindowTextW(gHTempEdit, A2W(b).c_str()); }
        SetWindowTextW(gHCtxEdit, std::to_wstring(gCtx).c_str());
        SetWindowTextW(gHMaxTokEdit, std::to_wstring(gMaxTok).c_str());
        LoadLicense();
        RefreshAllTexts();
        LayoutAll();
        { RECT rc; GetClientRect(h, &rc); gBaseClientW = rc.right; gBaseClientH = rc.bottom; }

        // приветствие в чат
        RichAppend(gHChatLog,
            gLang == 0
                ? L"Добро пожаловать! Задайте вопрос — всё считается на вашем компьютере, без облака.\n\n"
                : L"Welcome! Ask a question — everything runs on your computer, no cloud.\n\n",
            C_MUTED);

        gHistory.push_back({ L"system", SYS_PROMPT() });
        std::thread(ServerThread).detach();
        return 0;
    }

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* di = (DRAWITEMSTRUCT*)l;
        if (di->CtlType == ODT_BUTTON && di->hwndItem) {
            BtnInfo* bi = (BtnInfo*)GetWindowLongPtrW(di->hwndItem, GWLP_USERDATA);
            if (bi) { DrawButton(di, bi); return TRUE; }
        }
        break;
    }

    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)w;
        SetTextColor(dc, C_TEXT);
        SetBkColor(dc, C_EDIT);
        return (LRESULT)gBrushEdit;
    }

    case WM_SIZE: {
        // при изменении размера окна — перестроить содержимое под новый размер
        if (gBaseClientW > 0 && gBaseClientH > 0) {
            int cw = LOWORD(l), ch = HIWORD(l);
            if (cw > 200 && ch > 200) {
                double sx = (double)cw / gBaseClientW;
                double sy = (double)ch / gBaseClientH;
                double s = sx < sy ? sx : sy;   // меньший коэффициент — для шрифта, чтобы всё влазило
                gWinScale = s;
                if (gWinScale < 0.6) gWinScale = 0.6;
                if (gWinScale > 2.5) gWinScale = 2.5;
                gWinScaleX = sx;                // раздельные масштабы — чтобы контент заполнял окно
                gWinScaleY = sy;
                if (gWinScaleX < 0.6) gWinScaleX = 0.6;
                if (gWinScaleX > 2.5) gWinScaleX = 2.5;
                if (gWinScaleY < 0.6) gWinScaleY = 0.6;
                if (gWinScaleY > 2.5) gWinScaleY = 2.5;
                RescaleFonts();
                LayoutAll();
            }
        }
        return 0;
    }

    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)w;
        if ((HWND)w == 0) {} // noop
        HWND ctrl = (HWND)l;
        if (ctrl == gHTitle) {
            SetTextColor(dc, C_ACCENT);
            SetBkColor(dc, C_BG);
            return (LRESULT)gBrushBg;
        }
        SetTextColor(dc, C_MUTED);
        SetBkColor(dc, C_BG);
        return (LRESULT)gBrushBg;
    }

    case WM_CTLCOLORLISTBOX: {
        HDC dc = (HDC)w;
        SetTextColor(dc, C_TEXT);
        SetBkColor(dc, C_EDIT);
        return (LRESULT)gBrushEdit;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(h, &ps);
        // тонкие рамки полей убраны по просьбе пользователя
        // DrawEditBorder(hdc, gHChatLog);
        // DrawEditBorder(hdc, gHChatInput);
        // DrawEditBorder(hdc, gHSumIn);
        // DrawEditBorder(hdc, gHSumOut);
        // DrawEditBorder(hdc, gHTempEdit);
        // DrawEditBorder(hdc, gHCtxEdit);
        // DrawEditBorder(hdc, gHMaxTokEdit);
        EndPaint(h, &ps);
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDC_CHAT_SEND: OnChatSend(); return 0;
        case IDC_SUM_MAKE:  OnSummaryMake(); return 0;
        case IDC_LANG:
            gLang = 1 - gLang;
            SaveConfig();
            if (!gHistory.empty()) gHistory[0].second = SYS_PROMPT();
            RefreshAllTexts();
            return 0;
        case IDC_DOWNLOAD:
            if (gDownloading) SetStatusText(T(L"Модель уже скачивается…", L"Model already downloading…"));
            else if (!FindModelPath().empty()) SetStatusText(T(L"Модель уже есть в папке llm\\models.", L"Model already in llm\\models."));
            else std::thread(DownloadThread).detach();
            return 0;
        case IDC_RESTART:
            if (gSrvProc) { TerminateProcess(gSrvProc, 0); CloseHandle(gSrvProc); gSrvProc = NULL; }
            gServerReady = false;
            SetStatusText(T(L"Перезапускаю сервер…", L"Restarting server…"));
            std::thread(ServerThread).detach();
            return 0;
        case IDC_BUY:
            ShellExecuteW(h, L"open", BUY_URL, NULL, NULL, SW_SHOWNORMAL);
            return 0;
        case IDC_ACTIVATE:
            ActivateKeyFlow(h);
            return 0;
        case IDC_REMOVE_KEY:
            DeleteFileW((AppDataDir() + L"\\license.txt").c_str());
            gPro = false; RefreshLicUi();
            SetStatusText(T(L"Ключ удалён — снова FREE.", L"Key removed — back to FREE."));
            return 0;
        case IDC_APPLY_MODEL: {
            wchar_t buf[64];
            GetWindowTextW(gHTempEdit, buf, 64);   double t  = _wtof(buf);
            GetWindowTextW(gHCtxEdit,  buf, 64);   int  c  = _wtoi(buf);
            GetWindowTextW(gHMaxTokEdit, buf, 64); int  mt = _wtoi(buf);
            int oldCtx = gCtx;
            gTemp = t; gCtx = c; gMaxTok = mt;
            ClampModelParams();
            { char b[32]; snprintf(b, sizeof(b), "%.2f", gTemp); SetWindowTextW(gHTempEdit, A2W(b).c_str()); }
            SetWindowTextW(gHCtxEdit, std::to_wstring(gCtx).c_str());
            SetWindowTextW(gHMaxTokEdit, std::to_wstring(gMaxTok).c_str());
            SaveConfig();
            if (gCtx != oldCtx) {
                if (gSrvProc) { TerminateProcess(gSrvProc, 0); CloseHandle(gSrvProc); gSrvProc = NULL; }
                gServerReady = false;
                SetStatusText(T(L"Настройки сохранены. Контекст изменился — перезапускаю сервер…",
                                 L"Settings saved. Context changed — restarting server…"));
                std::thread(ServerThread).detach();
            } else {
                SetStatusText(T(L"Настройки ИИ-модели сохранены.", L"AI model settings saved."));
            }
            return 0;
        }
        default:
            if (LOWORD(w) >= 200 && LOWORD(w) < 203) {
                gTab = LOWORD(w) - 200;
                LayoutTab();
                InvalidateRect(gHMain, NULL, TRUE);   // полная перерисовка (сброс зависитей рамки скрытых полей)
                return 0;
            }
            break;
        }
        break;

    case WM_APP_STATUS: {
        DLog(L"statusRecv");
        std::wstring* s = (std::wstring*)l;
        if (s) { SetStatusText(*s); delete s; }
        return 0;
    }

    case WM_APP_TOK: {
        UpdateTokLabel();
        return 0;
    }

    case WM_APP_NO_MODEL: {
        if (!gNoModelShown) {
            gNoModelShown = true;
            std::wstring q = gLang == 0
                ? L"Для работы нужна локальная ИИ-модель: Qwen2.5-7B, ~4.4 ГБ\n"
                  L"(скачается один раз и останется на вашем ПК).\n\nСкачать сейчас?"
                : L"A local AI model is required: Qwen2.5-7B, ~4.4 GB\n"
                  L"(downloaded once and kept on your PC).\n\nDownload now?";
            if (MessageBoxW(h, q.c_str(), APP_NAME, MB_YESNO | MB_ICONQUESTION) == IDYES) {
                gTab = 2;
                LayoutTab();
                std::thread(DownloadThread).detach();
            }
        }
        return 0;
    }

    case WM_APP_CHUNK: {
        Job* j = gActiveJob;
        if (!j || (unsigned)w != j->id) break;
        std::wstring delta, acc;
        {
            std::lock_guard<std::mutex> lk(j->m);
            if (j->shown < j->acc.size()) {
                delta = j->acc.substr(j->shown);
                j->shown = j->acc.size();
            }
            acc = j->acc;
        }
        if (j->append) {
            if (!delta.empty()) RichAppend(j->target, delta, C_TEXT);
        } else {
            RichClear(j->target);
            if (!acc.empty()) RichAppend(j->target, acc, C_TEXT);
        }
        return 0;
    }

    case WM_APP_DONE: {
        Job* j = gActiveJob;
        if (!j || (unsigned)w != j->id) break;
        std::wstring err, acc;
        { std::lock_guard<std::mutex> lk(j->m); err = j->err; acc = j->acc; }
        if (j->target == gHChatLog) {
            if (!err.empty()) {
                RichAppend(gHChatLog, T(L"Ошибка: ", L"Error: ") + err + L"\n\n", RGB(255, 120, 120));
            } else {
                RichAppend(gHChatLog, L"\n", C_TEXT);
            }
            EnableWindow(gHChatSend, TRUE);
            SetFocus(gHChatInput);
            SetStatusText(gPro ? T(L"Готово. Pro.", L"Done. Pro.") : T(L"Готово. Free.", L"Done. Free."));
        } else {
            RichClear(gHSumOut);
            if (!err.empty()) RichAppend(gHSumOut, T(L"Ошибка: ", L"Error: ") + err, RGB(255, 120, 120));
            else RichAppend(gHSumOut, acc, C_TEXT);
            EnableWindow(gHSumBtn, TRUE);
            SetStatusText(err.empty() ? T(L"Готово.", L"Done.") : T(L"Ошибка саммари.", L"Summary error."));
        }
        delete j;
        gActiveJob = NULL;
        gBusy = false;
        return 0;
    }

    case WM_TIMER:
        if (w == 1 && gDownloading) {
            long long total = 0;
            const wchar_t* files[] = { MODEL_FILE, MODEL_FILE2 };
            for (const wchar_t* f : files) {
                std::wstring p = LlmDir() + L"\\models\\" + f;
                WIN32_FILE_ATTRIBUTE_DATA fd;
                if (GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fd))
                    total += ((long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            }
            SetStatusText(T(L"Скачивание модели: ", L"Downloading model: ") + GB(total) +
                          T(L" из ~4.4 ГБ …", L" of ~4.4 GB …"));
        }
        return 0;

    case WM_DESTROY:
        if (gSrvProc) { TerminateProcess(gSrvProc, 0); CloseHandle(gSrvProc); }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ------------------------------------------------------------------ entry point

int wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    // DPI-awareness + масштаб интерфейса под плотность экрана
    {
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        typedef BOOL(WINAPI* SetCtxFn)(DPI_AWARENESS_CONTEXT);
        SetCtxFn setCtx = (SetCtxFn)(void*)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
        if (setCtx) setCtx((DPI_AWARENESS_CONTEXT)-4);   // PER_MONITOR_AWARE_V2
        HDC sc = GetDC(NULL);
        int dpi = GetDeviceCaps(sc, LOGPIXELSY);
        ReleaseDC(NULL, sc);
        if (dpi > 0 && dpi != 96) gScale = (double)dpi / 96.0;
    }
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); // перекрашиваем в WM_CTLCOLORSTATIC
    wc.lpszClassName = L"SvoyAIWnd";
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    LoadConfig(); // до создания окна (для заголовка)
    std::wstring title = std::wstring(APP_NAME) + L" v" + APP_VERSION +
                         (gLang == 0 ? L" — приватный ИИ-ассистент на вашем ПК"
                                     : L" — private AI assistant on your PC");
    HWND h = CreateWindowExW(0, L"SvoyAIWnd", title.c_str(),
                             WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT, S(980), S(800),
                             NULL, NULL, hInst, NULL);
    ShowWindow(h, SW_SHOW);
    UpdateWindow(h);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}