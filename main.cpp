#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <dwmapi.h>
#include <objbase.h>
#include <gdiplus.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>

#include <atomic>
#include <thread>
#include <mutex>
#include <vector>
#include <string>
#include <cstring>
#include <cwchar>
#include <cstdio>
#include <cmath>
#include <algorithm>

#ifndef DWMWA_EXTENDED_FRAME_BOUNDS
#define DWMWA_EXTENDED_FRAME_BOUNDS 9
#endif
#ifndef DWMWA_CLOAKED
#define DWMWA_CLOAKED 14
#endif
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif
#ifndef WDA_NONE
#define WDA_NONE 0x00000000
#endif
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
#ifndef AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
#define AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM 0x80000000
#endif
#ifndef AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY
#define AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY 0x08000000
#endif

template <class T>
static void SafeRelease(T** ppT) {
    if (*ppT) {
        (*ppT)->Release();
        *ppT = nullptr;
    }
}

enum AppState {
    STATE_IDLE = 0,
    STATE_SELECTING,
    STATE_RECORDING,
    STATE_PAUSED
};

enum AudioMode {
    AUDIO_OFF = 0,
    AUDIO_SYSTEM = 1,
    AUDIO_MIC = 2
};

enum ButtonId {
    BTN_NONE = 0,
    BTN_SELECT,
    BTN_RECORD,
    BTN_PAUSE,
    BTN_FPS,
    BTN_AUDIO,
    BTN_CURSOR,
    BTN_FOLDER,
    BTN_STATUS,
    BTN_MIN,
    BTN_CLOSE
};

enum MenuCmdId {
    IDM_COPY_LAST = 2001,
    IDM_OPEN_DIR,
    IDM_CHANGE_DIR,
    IDM_TOGGLE_AUTOCOPY,
    IDM_TOGGLE_AUTOHIDE,
    IDM_TOGGLE_HIGHBITRATE,
    IDM_TOGGLE_LANG,
    IDM_RESELECT,
    IDM_START_STOP,
    IDM_SHOW_BAR,
    IDM_EXIT_APP
};

static constexpr UINT WM_APP_REC_STOPPED = WM_APP + 10;
static constexpr UINT WM_APP_REC_ERROR   = WM_APP + 11;
static constexpr UINT WM_APP_TRAYICON    = WM_APP + 12;

static constexpr int  HOTKEY_SELECT      = 101;
static constexpr int  HOTKEY_RECORD      = 102;
static constexpr int  HOTKEY_PAUSE       = 103;
static constexpr UINT_PTR TIMER_UI_TICK  = 1;
static constexpr UINT TRAY_ICON_ID       = 1;

struct ButtonRect {
    ButtonId id;
    RECT rc;
};

// Global state
static HINSTANCE g_hInst = nullptr;
static HICON     g_hAppIcon = nullptr;
static HWND      g_hwndMain = nullptr;
static HWND      g_hwndBorder = nullptr;
static HWND      g_hwndSelector = nullptr;
static ULONG_PTR g_gdiplusToken = 0;

static std::atomic<int>  g_state{STATE_IDLE};
static std::atomic<bool> g_stopRequested{false};
static std::atomic<bool> g_drawCursor{true};
static std::atomic<int>  g_fps{30};
static std::atomic<int>  g_audioMode{AUDIO_SYSTEM};
static std::atomic<bool> g_highBitrate{false};

static bool g_autoCopyClip = true;
static bool g_autoHideBar  = false;
static bool g_trayAdded    = false;
static bool g_isEnglish    = false;
static int  g_langPref     = -1; // -1 = auto OS language, 0 = zh-CN, 1 = en

static inline const wchar_t* TR(const wchar_t* zh, const wchar_t* en) {
    return g_isEnglish ? en : zh;
}

static bool g_hasRegion = false;
static bool g_autoStartAfterSelect = false;
static RECT g_captureRect = {0, 0, 0, 0};

static std::thread g_recordThread;
static std::mutex  g_pathMutex;
static std::wstring g_outputDir;
static std::wstring g_configPath;
static std::wstring g_lastSavedFile;
static std::wstring g_statusNotice;
static ULONGLONG    g_noticeExpireTick = 0;

static std::atomic<LONGLONG> g_elapsedMs{0};
static bool g_pulseOn = true;

// Toolbar UI state
static ButtonId   g_hoverBtn = BTN_NONE;
static ButtonId   g_downBtn  = BTN_NONE;
static ButtonRect g_buttons[12];
static int        g_buttonCount = 0;

// Selector resources (allocated only while choosing region, freed immediately after)
static HDC     g_selOrigDC = nullptr;
static HBITMAP g_selOrigBmp = nullptr;
static HBITMAP g_selOrigOld = nullptr;
static HDC     g_selDimDC = nullptr;
static HBITMAP g_selDimBmp = nullptr;
static HBITMAP g_selDimOld = nullptr;
static int     g_virtX = 0, g_virtY = 0, g_virtW = 0, g_virtH = 0;
static bool    g_selMouseDown = false;
static bool    g_selDragging  = false;
static POINT   g_selStartPt = {0, 0};
static POINT   g_selCurrPt  = {0, 0};
static std::vector<RECT> g_snapWindows;
static RECT    g_hoverWindowRect = {0, 0, 0, 0};
static bool    g_hasHoverWindow  = false;

// ---------------- DPI & Memory Utilities ----------------

static UINT GetWindowDpiCompat(HWND hwnd) {
    typedef UINT(WINAPI* GetDpiForWindowFn)(HWND);
    static GetDpiForWindowFn fn = reinterpret_cast<GetDpiForWindowFn>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    if (fn && hwnd) {
        UINT d = fn(hwnd);
        if (d > 0) return d;
    }
    HDC hdc = GetDC(nullptr);
    UINT dpi = hdc ? static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX)) : 96;
    if (hdc) ReleaseDC(nullptr, hdc);
    return dpi ? dpi : 96;
}

static int Scale(int px, UINT dpi) {
    return MulDiv(px, static_cast<int>(dpi), 96);
}

static void EnablePerMonitorDpi() {
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (hUser32) {
        typedef BOOL(WINAPI* SetDpiCtxFn)(HANDLE);
        auto fn = reinterpret_cast<SetDpiCtxFn>(
            GetProcAddress(hUser32, "SetProcessDpiAwarenessContext"));
        if (fn) {
            if (fn(reinterpret_cast<HANDLE>(-4))) return;
            if (fn(reinterpret_cast<HANDLE>(-3))) return;
        }
        typedef BOOL(WINAPI* SetDPIAwareFn)();
        auto fnLegacy = reinterpret_cast<SetDPIAwareFn>(
            GetProcAddress(hUser32, "SetProcessDPIAware"));
        if (fnLegacy) fnLegacy();
    }
}

static void TrimWorkingSet() {
    SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
}

// ---------------- Persistent Lightweight Config ----------------

static std::wstring GetConfigFilePath() {
    if (!g_configPath.empty()) return g_configPath;
    PWSTR pszAppData = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &pszAppData)) && pszAppData) {
        std::wstring dir = std::wstring(pszAppData) + L"\\LiteSnapRec";
        CoTaskMemFree(pszAppData);
        CreateDirectoryW(dir.c_str(), nullptr);
        g_configPath = dir + L"\\settings.ini";
    } else {
        wchar_t buf[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, buf, MAX_PATH);
        g_configPath = std::wstring(buf) + L".ini";
    }
    return g_configPath;
}

static std::wstring EnsureOutputDirectory() {
    if (!g_outputDir.empty()) {
        CreateDirectoryW(g_outputDir.c_str(), nullptr);
        return g_outputDir;
    }
    PWSTR pszDesktop = nullptr;
    std::wstring baseDir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &pszDesktop)) && pszDesktop) {
        baseDir = pszDesktop;
        CoTaskMemFree(pszDesktop);
    } else {
        wchar_t buf[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, buf, MAX_PATH);
        std::wstring exePath(buf);
        size_t pos = exePath.find_last_of(L"\\/");
        baseDir = (pos != std::wstring::npos) ? exePath.substr(0, pos) : L".";
    }
    g_outputDir = baseDir + (g_isEnglish ? L"\\Recordings" : L"\\录屏文件");
    CreateDirectoryW(g_outputDir.c_str(), nullptr);
    return g_outputDir;
}

static void LoadSettings() {
    std::wstring ini = GetConfigFilePath();
    bool osIsChinese = (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE);
    g_langPref = GetPrivateProfileIntW(L"Recorder", L"Language", -1, ini.c_str());
    if (g_langPref == 0) g_isEnglish = false;
    else if (g_langPref == 1) g_isEnglish = true;
    else g_isEnglish = !osIsChinese;

    int fps = GetPrivateProfileIntW(L"Recorder", L"FPS", 30, ini.c_str());
    if (fps != 24 && fps != 30 && fps != 60) fps = 30;
    g_fps.store(fps);

    int audio = GetPrivateProfileIntW(L"Recorder", L"AudioMode", AUDIO_SYSTEM, ini.c_str());
    if (audio < AUDIO_OFF || audio > AUDIO_MIC) audio = AUDIO_SYSTEM;
    g_audioMode.store(audio);

    g_drawCursor.store(GetPrivateProfileIntW(L"Recorder", L"DrawCursor", 1, ini.c_str()) != 0);
    g_highBitrate.store(GetPrivateProfileIntW(L"Recorder", L"HighBitrate", 0, ini.c_str()) != 0);
    g_autoCopyClip = GetPrivateProfileIntW(L"Recorder", L"AutoCopyClipboard", 1, ini.c_str()) != 0;
    g_autoHideBar  = GetPrivateProfileIntW(L"Recorder", L"AutoHideToolbar", 0, ini.c_str()) != 0;

    wchar_t dirBuf[MAX_PATH] = {};
    GetPrivateProfileStringW(L"Recorder", L"OutputDir", L"", dirBuf, MAX_PATH, ini.c_str());
    if (dirBuf[0] != L'\0') {
        g_outputDir = dirBuf;
    }
    EnsureOutputDirectory();
}

static void SaveSettings() {
    std::wstring ini = GetConfigFilePath();
    auto writeInt = [&](const wchar_t* key, int val) {
        wchar_t buf[32];
        std::swprintf(buf, 32, L"%d", val);
        WritePrivateProfileStringW(L"Recorder", key, buf, ini.c_str());
    };
    writeInt(L"Language", g_langPref);
    writeInt(L"FPS", g_fps.load());
    writeInt(L"AudioMode", g_audioMode.load());
    writeInt(L"DrawCursor", g_drawCursor.load() ? 1 : 0);
    writeInt(L"HighBitrate", g_highBitrate.load() ? 1 : 0);
    writeInt(L"AutoCopyClipboard", g_autoCopyClip ? 1 : 0);
    writeInt(L"AutoHideToolbar", g_autoHideBar ? 1 : 0);
    WritePrivateProfileStringW(L"Recorder", L"OutputDir", g_outputDir.c_str(), ini.c_str());
}

static std::wstring MakeNewOutputFilePath() {
    std::wstring dir = EnsureOutputDirectory();
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t name[128];
    std::swprintf(name, 128, g_isEnglish ? L"\\Rec_%04d%02d%02d_%02d%02d%02d.mp4" : L"\\录屏_%04d%02d%02d_%02d%02d%02d.mp4",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return dir + name;
}

// Copy recorded MP4 file onto Windows Clipboard (CF_HDROP) for instant Ctrl+V in WeChat / QQ / Explorer
static bool CopyFileToClipboard(HWND hwndOwner, const std::wstring& filePath) {
    if (filePath.empty() || GetFileAttributesW(filePath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        return false;
    }
    if (!OpenClipboard(hwndOwner)) return false;
    EmptyClipboard();

    size_t bytes = sizeof(DROPFILES) + (filePath.size() + 2) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
    bool ok = false;
    if (hMem) {
        auto* df = static_cast<DROPFILES*>(GlobalLock(hMem));
        if (df) {
            df->pFiles = sizeof(DROPFILES);
            df->fWide = TRUE;
            wchar_t* dst = reinterpret_cast<wchar_t*>(reinterpret_cast<BYTE*>(df) + sizeof(DROPFILES));
            std::memcpy(dst, filePath.c_str(), (filePath.size() + 1) * sizeof(wchar_t));
            dst[filePath.size() + 1] = L'\0'; // Double null-terminated
            GlobalUnlock(hMem);
            if (SetClipboardData(CF_HDROP, hMem)) {
                ok = true;
                hMem = nullptr; // Owned by clipboard now
            }
        }
        if (hMem) GlobalFree(hMem);
    }
    CloseClipboard();
    return ok;
}

// ---------------- System Tray Support ----------------

static void UpdateTrayTooltip() {
    if (!g_trayAdded || !g_hwndMain) return;
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_hwndMain;
    nid.uID = TRAY_ICON_ID;
    nid.uFlags = NIF_TIP;
    int st = g_state.load();
    if (st == STATE_RECORDING) {
        std::wcsncpy(nid.szTip, TR(L"轻录屏 - 正在录制 (单击或按 F9 结束)", L"LiteSnapRec - Recording (Click or F9 to Stop)"), 127);
    } else if (st == STATE_PAUSED) {
        std::wcsncpy(nid.szTip, TR(L"轻录屏 - 已暂停 (按 F10 继续 / F9 结束)", L"LiteSnapRec - Paused (F10 Resume / F9 Stop)"), 127);
    } else {
        std::wcsncpy(nid.szTip, TR(L"轻录屏 - 极简区域录屏 (F8 框选 / F9 录制)", L"LiteSnapRec - Region Recorder (F8 Select / F9 Rec)"), 127);
    }
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

static void InitTrayIcon(HWND hwnd) {
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = TRAY_ICON_ID;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAYICON;
    nid.hIcon = g_hAppIcon ? g_hAppIcon : LoadIconW(nullptr, IDI_APPLICATION);
    std::wcsncpy(nid.szTip, TR(L"轻录屏 - 极简区域录屏 (F8 框选 / F9 录制)", L"LiteSnapRec - Region Recorder (F8 Select / F9 Rec)"), 127);
    g_trayAdded = (Shell_NotifyIconW(NIM_ADD, &nid) == TRUE);
}

static void RemoveTrayIcon(HWND hwnd) {
    if (!g_trayAdded) return;
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = TRAY_ICON_ID;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    g_trayAdded = false;
}

// ---------------- Geometry & Window Snap Helpers ----------------

static RECT ClampEvenRect(RECT r) {
    int vx1 = g_virtX;
    int vy1 = g_virtY;
    int vx2 = g_virtX + g_virtW;
    int vy2 = g_virtY + g_virtH;

    int left   = (std::max)(vx1, (std::min)(static_cast<int>(r.left), vx2));
    int top    = (std::max)(vy1, (std::min)(static_cast<int>(r.top), vy2));
    int right  = (std::max)(vx1, (std::min)(static_cast<int>(r.right), vx2));
    int bottom = (std::max)(vy1, (std::min)(static_cast<int>(r.bottom), vy2));

    if (right < left) std::swap(left, right);
    if (bottom < top) std::swap(top, bottom);

    int w = (right - left) & ~1;
    int h = (bottom - top) & ~1;
    RECT out = {left, top, left + w, top + h};
    return out;
}

static RECT NormalizeSelectionRect(POINT a, POINT b) {
    RECT raw = {
        (std::min)(a.x, b.x),
        (std::min)(a.y, b.y),
        (std::max)(a.x, b.x),
        (std::max)(a.y, b.y)
    };
    return ClampEvenRect(raw);
}

static BOOL CALLBACK EnumSnapWindowsProc(HWND hwnd, LPARAM) {
    if (hwnd == g_hwndMain || hwnd == g_hwndBorder || hwnd == g_hwndSelector) return TRUE;
    if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) return TRUE;

    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
        return TRUE;
    }

    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (exStyle & WS_EX_TRANSPARENT) return TRUE;

    RECT rc = {};
    if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &rc, sizeof(rc)))) {
        GetWindowRect(hwnd, &rc);
    }
    rc = ClampEvenRect(rc);
    if ((rc.right - rc.left) >= 80 && (rc.bottom - rc.top) >= 80) {
        g_snapWindows.push_back(rc);
    }
    return TRUE;
}

static void UpdateHoverSnapWindow(POINT screenPt) {
    g_hasHoverWindow = false;
    for (const auto& rc : g_snapWindows) {
        if (PtInRect(&rc, screenPt)) {
            g_hoverWindowRect = rc;
            g_hasHoverWindow = true;
            return;
        }
    }
}

static void UpdateBorderWindow() {
    if (!g_hwndBorder) return;
    int st = g_state.load();
    if (!g_hasRegion || st == STATE_SELECTING) {
        ShowWindow(g_hwndBorder, SW_HIDE);
        return;
    }
    const int pad = 3;
    int x = g_captureRect.left - pad;
    int y = g_captureRect.top - pad;
    int w = (g_captureRect.right - g_captureRect.left) + pad * 2;
    int h = (g_captureRect.bottom - g_captureRect.top) + pad * 2;
    SetWindowPos(g_hwndBorder, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_hwndBorder, nullptr, FALSE);
}

static void PositionToolbarNearSelection() {
    if (!g_hwndMain || !g_hasRegion) return;
    RECT rcWnd;
    GetWindowRect(g_hwndMain, &rcWnd);
    int barW = rcWnd.right - rcWnd.left;
    int barH = rcWnd.bottom - rcWnd.top;

    HMONITOR hMon = MonitorFromRect(&g_captureRect, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    RECT work = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (GetMonitorInfoW(hMon, &mi)) {
        work = mi.rcWork;
    }

    int x = g_captureRect.left + ((g_captureRect.right - g_captureRect.left) - barW) / 2;
    x = (std::max)(static_cast<int>(work.left) + 8, (std::min)(x, static_cast<int>(work.right) - barW - 8));

    int y = g_captureRect.bottom + 12;
    if (y + barH > work.bottom - 8) {
        y = g_captureRect.top - barH - 12;
    }
    if (y < work.top + 8) {
        y = work.top + 12;
    }
    SetWindowPos(g_hwndMain, HWND_TOPMOST, x, y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
}

// ---------------- WASAPI Audio Capture Helper ----------------

struct WasapiCapture {
    IMMDeviceEnumerator* pEnum = nullptr;
    IMMDevice*           pDevice = nullptr;
    IAudioClient*        pClient = nullptr;
    IAudioCaptureClient* pCapture = nullptr;
    UINT32               sampleRate = 48000;
    UINT32               channels = 2;
    bool                 active = false;

    bool Init(int audioMode) {
        if (audioMode == AUDIO_OFF) return false;

        HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                      __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&pEnum));
        if (FAILED(hr)) return false;

        EDataFlow flow = (audioMode == AUDIO_SYSTEM) ? eRender : eCapture;
        hr = pEnum->GetDefaultAudioEndpoint(flow, eConsole, &pDevice);
        if (FAILED(hr) || !pDevice) {
            Cleanup();
            return false;
        }

        hr = pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&pClient));
        if (FAILED(hr) || !pClient) {
            Cleanup();
            return false;
        }

        // Request 48kHz (fallback 44.1kHz) stereo 16-bit PCM via Windows Audio Engine auto-converter
        DWORD flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        if (audioMode == AUDIO_SYSTEM) {
            flags |= AUDCLNT_STREAMFLAGS_LOOPBACK;
        }

        const UINT32 rates[2] = {48000, 44100};
        bool initialized = false;
        for (UINT32 rate : rates) {
            WAVEFORMATEX wfx = {};
            wfx.wFormatTag = WAVE_FORMAT_PCM;
            wfx.nChannels = 2;
            wfx.nSamplesPerSec = rate;
            wfx.wBitsPerSample = 16;
            wfx.nBlockAlign = 4;
            wfx.nAvgBytesPerSec = rate * 4;

            hr = pClient->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 1000000, 0, &wfx, nullptr);
            if (SUCCEEDED(hr)) {
                sampleRate = rate;
                channels = 2;
                initialized = true;
                break;
            }
        }

        if (!initialized) {
            Cleanup();
            return false;
        }

        hr = pClient->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&pCapture));
        if (FAILED(hr) || !pCapture) {
            Cleanup();
            return false;
        }

        hr = pClient->Start();
        if (FAILED(hr)) {
            Cleanup();
            return false;
        }

        active = true;
        return true;
    }

    void Cleanup() {
        if (pClient && active) {
            pClient->Stop();
        }
        active = false;
        SafeRelease(&pCapture);
        SafeRelease(&pClient);
        SafeRelease(&pDevice);
        SafeRelease(&pEnum);
    }

    ~WasapiCapture() {
        Cleanup();
    }
};

// ---------------- Animated Cursor & Click Ripple Renderer ----------------

struct ClickRipple {
    ULONGLONG startTick = 0;
    POINT     pt = {0, 0};
    bool      isRight = false;
    bool      wasDown = false;
};

static void DrawCursorIntoFrame(HDC hdcMem, int capLeft, int capTop, ClickRipple& leftRip, ClickRipple& rightRip) {
    CURSORINFO ci = {};
    ci.cbSize = sizeof(ci);
    if (!GetCursorInfo(&ci) || !(ci.flags & CURSOR_SHOWING)) return;

    ULONGLONG now = GetTickCount64();
    bool lDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    bool rDown = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;

    if (lDown && !leftRip.wasDown) {
        leftRip.startTick = now;
        leftRip.pt = ci.ptScreenPos;
        leftRip.isRight = false;
    }
    leftRip.wasDown = lDown;

    if (rDown && !rightRip.wasDown) {
        rightRip.startTick = now;
        rightRip.pt = ci.ptScreenPos;
        rightRip.isRight = true;
    }
    rightRip.wasDown = rDown;

    // Anti-aliased expanding click ripples (260ms lifetime)
    auto drawRipple = [&](const ClickRipple& rip) {
        if (rip.startTick == 0 || now < rip.startTick) return;
        ULONGLONG elapsed = now - rip.startTick;
        if (elapsed >= 260) return;

        float t = static_cast<float>(elapsed) / 260.0f;
        float radius = 7.0f + t * 17.0f;
        BYTE alpha = static_cast<BYTE>((1.0f - t) * 215.0f);

        Gdiplus::Graphics g(hdcMem);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::Color col = rip.isRight
            ? Gdiplus::Color(alpha, 56, 189, 248)
            : Gdiplus::Color(alpha, 250, 204, 21);
        Gdiplus::Pen pen(col, 2.2f);
        float rx = static_cast<float>(rip.pt.x - capLeft);
        float ry = static_cast<float>(rip.pt.y - capTop);
        g.DrawEllipse(&pen, rx - radius, ry - radius, radius * 2.0f, radius * 2.0f);
    };

    drawRipple(leftRip);
    drawRipple(rightRip);

    int cx = ci.ptScreenPos.x - capLeft;
    int cy = ci.ptScreenPos.y - capTop;

    ICONINFO ii = {};
    int hotX = 0, hotY = 0;
    if (GetIconInfo(ci.hCursor, &ii)) {
        hotX = static_cast<int>(ii.xHotspot);
        hotY = static_cast<int>(ii.yHotspot);
        if (ii.hbmMask) DeleteObject(ii.hbmMask);
        if (ii.hbmColor) DeleteObject(ii.hbmColor);
    }
    DrawIconEx(hdcMem, cx - hotX, cy - hotY, ci.hCursor, 0, 0, 0, nullptr, DI_NORMAL);
}

// ---------------- Media Foundation H.264 + AAC MP4 SinkWriter ----------------

static bool InitSinkWriter(const std::wstring& outPath, UINT32 width, UINT32 height, UINT32 fps,
                           bool highQuality, const WasapiCapture* pAudio,
                           IMFSinkWriter** ppWriter, DWORD* pVideoStreamIdx,
                           DWORD* pAudioStreamIdx, bool* pHasAudioStream) {
    *ppWriter = nullptr;
    *pVideoStreamIdx = 0;
    *pAudioStreamIdx = 0;
    *pHasAudioStream = false;

    IMFAttributes* pAttrs = nullptr;
    IMFSinkWriter* pWriter = nullptr;
    IMFMediaType*  pVidOut = nullptr;
    IMFMediaType*  pVidIn  = nullptr;

    HRESULT hr = MFCreateAttributes(&pAttrs, 3);
    if (SUCCEEDED(hr)) {
        pAttrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);
        pAttrs->SetUINT32(MF_LOW_LATENCY, FALSE);
        pAttrs->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4);
    }

    if (SUCCEEDED(hr)) {
        hr = MFCreateSinkWriterFromURL(outPath.c_str(), nullptr, pAttrs, &pWriter);
    }

    UINT64 pixelsPerSec = static_cast<UINT64>(width) * static_cast<UINT64>(height) * static_cast<UINT64>(fps);
    UINT64 divFactor = highQuality ? 4 : 7;
    UINT64 minBr = highQuality ? 3000000ULL : 1800000ULL;
    UINT64 maxBr = highQuality ? 28000000ULL : 18000000ULL;
    UINT32 bitrate = static_cast<UINT32>((std::max)(minBr, (std::min)(maxBr, pixelsPerSec / divFactor)));

    if (SUCCEEDED(hr)) hr = MFCreateMediaType(&pVidOut);
    if (SUCCEEDED(hr)) hr = pVidOut->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    if (SUCCEEDED(hr)) hr = pVidOut->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
    if (SUCCEEDED(hr)) hr = pVidOut->SetUINT32(MF_MT_AVG_BITRATE, bitrate);
    if (SUCCEEDED(hr)) hr = pVidOut->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    if (SUCCEEDED(hr)) hr = pVidOut->SetUINT32(MF_MT_MPEG2_PROFILE, 100); // eAVEncH264VProfile_High for sharp UI text
    if (SUCCEEDED(hr)) hr = MFSetAttributeSize(pVidOut, MF_MT_FRAME_SIZE, width, height);
    if (SUCCEEDED(hr)) hr = MFSetAttributeRatio(pVidOut, MF_MT_FRAME_RATE, fps, 1);
    if (SUCCEEDED(hr)) hr = MFSetAttributeRatio(pVidOut, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);

    DWORD vidIdx = 0;
    if (SUCCEEDED(hr)) hr = pWriter->AddStream(pVidOut, &vidIdx);

    if (SUCCEEDED(hr)) hr = MFCreateMediaType(&pVidIn);
    if (SUCCEEDED(hr)) hr = pVidIn->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    if (SUCCEEDED(hr)) hr = pVidIn->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    if (SUCCEEDED(hr)) hr = pVidIn->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    if (SUCCEEDED(hr)) hr = pVidIn->SetUINT32(MF_MT_DEFAULT_STRIDE, width * 4);
    if (SUCCEEDED(hr)) hr = MFSetAttributeSize(pVidIn, MF_MT_FRAME_SIZE, width, height);
    if (SUCCEEDED(hr)) hr = MFSetAttributeRatio(pVidIn, MF_MT_FRAME_RATE, fps, 1);
    if (SUCCEEDED(hr)) hr = MFSetAttributeRatio(pVidIn, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);

    if (SUCCEEDED(hr)) hr = pWriter->SetInputMediaType(vidIdx, pVidIn, nullptr);

    // Optional AAC Audio Stream
    if (SUCCEEDED(hr) && pAudio && pAudio->active) {
        IMFMediaType* pAudOut = nullptr;
        IMFMediaType* pAudIn  = nullptr;
        HRESULT hrA = MFCreateMediaType(&pAudOut);
        if (SUCCEEDED(hrA)) hrA = pAudOut->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        if (SUCCEEDED(hrA)) hrA = pAudOut->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_AAC);
        if (SUCCEEDED(hrA)) hrA = pAudOut->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        if (SUCCEEDED(hrA)) hrA = pAudOut->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, pAudio->sampleRate);
        if (SUCCEEDED(hrA)) hrA = pAudOut->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, pAudio->channels);
        if (SUCCEEDED(hrA)) hrA = pAudOut->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 20000); // 160 kbps AAC

        DWORD audIdx = 0;
        if (SUCCEEDED(hrA)) hrA = pWriter->AddStream(pAudOut, &audIdx);

        if (SUCCEEDED(hrA)) hrA = MFCreateMediaType(&pAudIn);
        if (SUCCEEDED(hrA)) hrA = pAudIn->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        if (SUCCEEDED(hrA)) hrA = pAudIn->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
        if (SUCCEEDED(hrA)) hrA = pAudIn->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        if (SUCCEEDED(hrA)) hrA = pAudIn->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, pAudio->sampleRate);
        if (SUCCEEDED(hrA)) hrA = pAudIn->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, pAudio->channels);
        if (SUCCEEDED(hrA)) hrA = pAudIn->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
        if (SUCCEEDED(hrA)) hrA = pAudIn->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, pAudio->sampleRate * 4);

        if (SUCCEEDED(hrA)) hrA = pWriter->SetInputMediaType(audIdx, pAudIn, nullptr);
        if (SUCCEEDED(hrA)) {
            *pAudioStreamIdx = audIdx;
            *pHasAudioStream = true;
        }

        SafeRelease(&pAudOut);
        SafeRelease(&pAudIn);
    }

    if (SUCCEEDED(hr)) hr = pWriter->BeginWriting();

    SafeRelease(&pAttrs);
    SafeRelease(&pVidOut);
    SafeRelease(&pVidIn);

    if (SUCCEEDED(hr)) {
        *ppWriter = pWriter;
        *pVideoStreamIdx = vidIdx;
        return true;
    }
    SafeRelease(&pWriter);
    return false;
}

static void WritePcmSampleToSink(IMFSinkWriter* pWriter, DWORD audStreamIdx,
                                 const BYTE* pcmData, DWORD cbBytes,
                                 LONGLONG sampleTimeHns, LONGLONG durationHns) {
    if (!pWriter || cbBytes == 0) return;
    IMFMediaBuffer* pBuf = nullptr;
    if (FAILED(MFCreateMemoryBuffer(cbBytes, &pBuf))) return;

    BYTE* pDst = nullptr;
    if (SUCCEEDED(pBuf->Lock(&pDst, nullptr, nullptr))) {
        if (pcmData) {
            std::memcpy(pDst, pcmData, cbBytes);
        } else {
            std::memset(pDst, 0, cbBytes);
        }
        pBuf->Unlock();
        pBuf->SetCurrentLength(cbBytes);

        IMFSample* pSample = nullptr;
        if (SUCCEEDED(MFCreateSample(&pSample))) {
            pSample->AddBuffer(pBuf);
            pSample->SetSampleTime(sampleTimeHns);
            pSample->SetSampleDuration(durationHns);
            pWriter->WriteSample(audStreamIdx, pSample);
            SafeRelease(&pSample);
        }
    }
    SafeRelease(&pBuf);
}

static void DrainAudioToSink(WasapiCapture& audio, IMFSinkWriter* pWriter, DWORD audStreamIdx,
                             bool isPaused, LONGLONG targetVideoHns, LONGLONG& audioPtsHns) {
    if (!audio.active || !audio.pCapture) return;

    UINT32 packetFrames = 0;
    while (SUCCEEDED(audio.pCapture->GetNextPacketSize(&packetFrames)) && packetFrames > 0) {
        BYTE* pData = nullptr;
        UINT32 numFrames = 0;
        DWORD flags = 0;
        if (FAILED(audio.pCapture->GetBuffer(&pData, &numFrames, &flags, nullptr, nullptr))) {
            break;
        }
        if (!isPaused && numFrames > 0 && pWriter) {
            DWORD cbBytes = numFrames * 4; // 16-bit stereo = 4 bytes/frame
            LONGLONG durHns = (static_cast<LONGLONG>(numFrames) * 10000000LL) / audio.sampleRate;
            const BYTE* src = (flags & AUDCLNT_BUFFERFLAGS_SILENT) ? nullptr : pData;
            WritePcmSampleToSink(pWriter, audStreamIdx, src, cbBytes, audioPtsHns, durHns);
            audioPtsHns += durHns;
        }
        audio.pCapture->ReleaseBuffer(numFrames);
    }

    // If WASAPI loopback is silent (no app playing audio), pad silence so A/V clocks stay tightly synced
    if (!isPaused && pWriter && targetVideoHns - audioPtsHns > 400000LL) { // > 40ms gap
        LONGLONG gapHns = targetVideoHns - audioPtsHns;
        UINT32 silentFrames = static_cast<UINT32>((gapHns * audio.sampleRate) / 10000000LL);
        if (silentFrames > 0) {
            LONGLONG durHns = (static_cast<LONGLONG>(silentFrames) * 10000000LL) / audio.sampleRate;
            WritePcmSampleToSink(pWriter, audStreamIdx, nullptr, silentFrames * 4, audioPtsHns, durHns);
            audioPtsHns += durHns;
        }
    }
}

static void RecordWorker(RECT capRect, int fps, int audioMode, bool highQuality,
                         std::wstring outFile, HWND notifyHwnd) {
    HRESULT hrCo = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    HRESULT hrMf = MFStartup(MF_VERSION);
    if (FAILED(hrMf)) {
        if (SUCCEEDED(hrCo)) CoUninitialize();
        if (notifyHwnd) PostMessageW(notifyHwnd, WM_APP_REC_ERROR, 1, 0);
        return;
    }

    const int width  = (capRect.right - capRect.left) & ~1;
    const int height = (capRect.bottom - capRect.top) & ~1;
    const DWORD cbFrame = static_cast<DWORD>(width * height * 4);

    WasapiCapture audio;
    audio.Init(audioMode);

    IMFSinkWriter* pWriter = nullptr;
    DWORD videoStreamIdx = 0;
    DWORD audioStreamIdx = 0;
    bool  hasAudioStream = false;

    if (width < 16 || height < 16 ||
        !InitSinkWriter(outFile, static_cast<UINT32>(width), static_cast<UINT32>(height),
                        static_cast<UINT32>(fps), highQuality, &audio,
                        &pWriter, &videoStreamIdx, &audioStreamIdx, &hasAudioStream)) {
        audio.Cleanup();
        MFShutdown();
        if (SUCCEEDED(hrCo)) CoUninitialize();
        if (notifyHwnd) PostMessageW(notifyHwnd, WM_APP_REC_ERROR, 2, 0);
        return;
    }

    if (!hasAudioStream) {
        audio.Cleanup();
    }

    HDC hdcScreen = GetDC(nullptr);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height; // Negative height = top-down DIB matching positive MF_MT_DEFAULT_STRIDE
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pDibBits = nullptr;
    HBITMAP hDib = CreateDIBSection(hdcScreen, &bmi, DIB_RGB_COLORS, &pDibBits, nullptr, 0);
    HGDIOBJ hOldBmp = hDib ? SelectObject(hdcMem, hDib) : nullptr;

    HANDLE hTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!hTimer) {
        hTimer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }

    LARGE_INTEGER qpcFreq, qpcLast;
    QueryPerformanceFrequency(&qpcFreq);
    QueryPerformanceCounter(&qpcLast);

    const LONGLONG frameDurationHns = 10000000LL / fps;
    LONGLONG activeHns = 0;
    LONGLONG nextSampleHns = 0;
    LONGLONG audioPtsHns = 0;
    LONGLONG framesWritten = 0;
    ClickRipple leftRip, rightRip;

    while (!g_stopRequested.load(std::memory_order_relaxed) && hDib && pDibBits) {
        LARGE_INTEGER qpcNow;
        QueryPerformanceCounter(&qpcNow);
        LONGLONG deltaTicks = qpcNow.QuadPart - qpcLast.QuadPart;
        qpcLast = qpcNow;

        int st = g_state.load(std::memory_order_relaxed);
        if (st == STATE_PAUSED) {
            if (hasAudioStream) {
                DrainAudioToSink(audio, pWriter, audioStreamIdx, true, activeHns, audioPtsHns);
            }
            LARGE_INTEGER due;
            due.QuadPart = -200000LL;
            if (hTimer) {
                SetWaitableTimer(hTimer, &due, 0, nullptr, nullptr, FALSE);
                WaitForSingleObject(hTimer, 25);
            } else {
                Sleep(20);
            }
            continue;
        }

        activeHns += (deltaTicks * 10000000LL) / qpcFreq.QuadPart;
        g_elapsedMs.store(activeHns / 10000LL, std::memory_order_relaxed);

        if (hasAudioStream) {
            DrainAudioToSink(audio, pWriter, audioStreamIdx, false, activeHns, audioPtsHns);
        }

        if (activeHns >= nextSampleHns) {
            BitBlt(hdcMem, 0, 0, width, height, hdcScreen, capRect.left, capRect.top, SRCCOPY);

            if (g_drawCursor.load(std::memory_order_relaxed)) {
                DrawCursorIntoFrame(hdcMem, capRect.left, capRect.top, leftRip, rightRip);
            }
            GdiFlush();

            IMFMediaBuffer* pBuffer = nullptr;
            HRESULT hrBuf = MFCreate2DMediaBuffer(static_cast<DWORD>(width), static_cast<DWORD>(height),
                                                  MFVideoFormat_RGB32.Data1, FALSE, &pBuffer);
            if (SUCCEEDED(hrBuf) && pBuffer) {
                IMF2DBuffer* p2D = nullptr;
                bool copied = false;
                if (SUCCEEDED(pBuffer->QueryInterface(IID_PPV_ARGS(&p2D))) && p2D) {
                    BYTE* pScanline0 = nullptr;
                    LONG lPitch = 0;
                    if (SUCCEEDED(p2D->Lock2D(&pScanline0, &lPitch))) {
                        MFCopyImage(pScanline0, lPitch, static_cast<const BYTE*>(pDibBits),
                                    width * 4, static_cast<DWORD>(width * 4), static_cast<DWORD>(height));
                        p2D->Unlock2D();
                        copied = true;
                    }
                    SafeRelease(&p2D);
                }
                if (!copied) {
                    BYTE* pDst = nullptr;
                    if (SUCCEEDED(pBuffer->Lock(&pDst, nullptr, nullptr))) {
                        std::memcpy(pDst, pDibBits, cbFrame);
                        pBuffer->Unlock();
                        copied = true;
                    }
                }
                if (copied) {
                    pBuffer->SetCurrentLength(cbFrame);
                    IMFSample* pSample = nullptr;
                    if (SUCCEEDED(MFCreateSample(&pSample))) {
                        pSample->AddBuffer(pBuffer);
                        pSample->SetSampleTime(nextSampleHns);
                        pSample->SetSampleDuration(frameDurationHns);
                        pWriter->WriteSample(videoStreamIdx, pSample);
                        SafeRelease(&pSample);
                        framesWritten++;
                    }
                }
                SafeRelease(&pBuffer);
            }

            nextSampleHns += frameDurationHns;
            if (nextSampleHns < activeHns - frameDurationHns * 2) {
                nextSampleHns = activeHns;
            }
        }

        LONGLONG waitHns = nextSampleHns - activeHns;
        if (waitHns > 5000) {
            LONGLONG sleepCap = (std::min)(waitHns, 120000LL); // Wake at least every 12ms for smooth WASAPI drain
            LARGE_INTEGER due;
            due.QuadPart = -sleepCap;
            if (hTimer) {
                SetWaitableTimer(hTimer, &due, 0, nullptr, nullptr, FALSE);
                WaitForSingleObject(hTimer, 50);
            } else {
                Sleep(static_cast<DWORD>(sleepCap / 10000LL));
            }
        }
    }

    audio.Cleanup();

    if (pWriter) {
        pWriter->Finalize();
        SafeRelease(&pWriter);
    }

    if (hTimer) CloseHandle(hTimer);
    if (hOldBmp) SelectObject(hdcMem, hOldBmp);
    if (hDib) DeleteObject(hDib);
    if (hdcMem) DeleteDC(hdcMem);
    if (hdcScreen) ReleaseDC(nullptr, hdcScreen);

    MFShutdown();
    if (SUCCEEDED(hrCo)) CoUninitialize();
    TrimWorkingSet();

    if (notifyHwnd) {
        PostMessageW(notifyHwnd, WM_APP_REC_STOPPED, static_cast<WPARAM>(framesWritten), 0);
    }
}

// ---------------- Recording Lifecycle Controls ----------------

static void StartRecording() {
    int st = g_state.load();
    if (st == STATE_RECORDING || st == STATE_PAUSED) return;
    if (!g_hasRegion) return;

    if (g_recordThread.joinable()) {
        g_recordThread.join();
    }

    std::wstring outPath = MakeNewOutputFilePath();
    {
        std::lock_guard<std::mutex> lk(g_pathMutex);
        g_lastSavedFile = outPath;
    }

    g_stopRequested.store(false);
    g_elapsedMs.store(0);
    g_pulseOn = true;
    g_state.store(STATE_RECORDING);

    SetWindowDisplayAffinity(g_hwndMain, WDA_EXCLUDEFROMCAPTURE);
    if (g_hwndBorder) SetWindowDisplayAffinity(g_hwndBorder, WDA_EXCLUDEFROMCAPTURE);

    UpdateTrayTooltip();
    UpdateBorderWindow();

    if (g_autoHideBar) {
        ShowWindow(g_hwndMain, SW_HIDE);
    } else {
        InvalidateRect(g_hwndMain, nullptr, FALSE);
    }

    g_recordThread = std::thread(RecordWorker, g_captureRect, g_fps.load(),
                                 g_audioMode.load(), g_highBitrate.load(), outPath, g_hwndMain);
}

static void StopRecording(bool waitSync = false) {
    int st = g_state.load();
    if (st != STATE_RECORDING && st != STATE_PAUSED) return;

    g_stopRequested.store(true);
    if (waitSync && g_recordThread.joinable()) {
        g_recordThread.join();
        g_state.store(STATE_IDLE);
        SetWindowDisplayAffinity(g_hwndMain, WDA_NONE);
    }
}

static void TogglePauseRecording() {
    int st = g_state.load();
    if (st == STATE_RECORDING) {
        g_state.store(STATE_PAUSED);
    } else if (st == STATE_PAUSED) {
        g_state.store(STATE_RECORDING);
    }
    UpdateTrayTooltip();
    UpdateBorderWindow();
    InvalidateRect(g_hwndMain, nullptr, FALSE);
}

static void OpenOutputFolder(bool selectLatest) {
    std::wstring dir = EnsureOutputDirectory();
    std::wstring latest;
    {
        std::lock_guard<std::mutex> lk(g_pathMutex);
        latest = g_lastSavedFile;
    }
    if (selectLatest && !latest.empty() && GetFileAttributesW(latest.c_str()) != INVALID_FILE_ATTRIBUTES) {
        std::wstring param = L"/select,\"" + latest + L"\"";
        ShellExecuteW(nullptr, L"open", L"explorer.exe", param.c_str(), nullptr, SW_SHOWNORMAL);
    } else {
        ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

static void ChooseOutputDirectory(HWND hwndOwner) {
    IFileOpenDialog* pDlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&pDlg))) && pDlg) {
        DWORD opts = 0;
        if (SUCCEEDED(pDlg->GetOptions(&opts))) {
            pDlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        }
        pDlg->SetTitle(TR(L"选择录屏视频保存文件夹", L"Select Output Folder for Recordings"));
        if (SUCCEEDED(pDlg->Show(hwndOwner))) {
            IShellItem* pItem = nullptr;
            if (SUCCEEDED(pDlg->GetResult(&pItem)) && pItem) {
                PWSTR pszPath = nullptr;
                if (SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszPath)) && pszPath) {
                    g_outputDir = pszPath;
                    CreateDirectoryW(g_outputDir.c_str(), nullptr);
                    SaveSettings();
                    g_statusNotice = TR(L"✓ 保存目录已更新", L"✓ Folder Updated");
                    g_noticeExpireTick = GetTickCount64() + 4000;
                    InvalidateRect(g_hwndMain, nullptr, FALSE);
                    CoTaskMemFree(pszPath);
                }
                pItem->Release();
            }
        }
        pDlg->Release();
    }
}

// ---------------- Region Selection Overlay (Window Snap + 4x Magnifier) ----------------

static void FreeSelectorBitmaps() {
    g_snapWindows.clear();
    g_snapWindows.shrink_to_fit();
    if (g_selOrigDC) {
        if (g_selOrigOld) SelectObject(g_selOrigDC, g_selOrigOld);
        if (g_selOrigBmp) DeleteObject(g_selOrigBmp);
        DeleteDC(g_selOrigDC);
        g_selOrigDC = nullptr;
        g_selOrigBmp = nullptr;
        g_selOrigOld = nullptr;
    }
    if (g_selDimDC) {
        if (g_selDimOld) SelectObject(g_selDimDC, g_selDimOld);
        if (g_selDimBmp) DeleteObject(g_selDimBmp);
        DeleteDC(g_selDimDC);
        g_selDimDC = nullptr;
        g_selDimBmp = nullptr;
        g_selDimOld = nullptr;
    }
    TrimWorkingSet();
}

static void BeginRegionSelection(bool autoStart) {
    int st = g_state.load();
    if (st == STATE_RECORDING || st == STATE_PAUSED || st == STATE_SELECTING) return;

    g_autoStartAfterSelect = autoStart;
    g_state.store(STATE_SELECTING);

    ShowWindow(g_hwndBorder, SW_HIDE);
    ShowWindow(g_hwndMain, SW_HIDE);
    DwmFlush();

    g_virtX = GetSystemMetrics(SM_XVIRTUALSCREEN);
    g_virtY = GetSystemMetrics(SM_YVIRTUALSCREEN);
    g_virtW = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    g_virtH = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    FreeSelectorBitmaps();
    EnumWindows(EnumSnapWindowsProc, 0);

    HDC hdcScreen = GetDC(nullptr);
    g_selOrigDC = CreateCompatibleDC(hdcScreen);
    g_selDimDC  = CreateCompatibleDC(hdcScreen);

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = g_virtW;
    bmi.bmiHeader.biHeight = -g_virtH;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pOrigBits = nullptr;
    void* pDimBits  = nullptr;
    g_selOrigBmp = CreateDIBSection(hdcScreen, &bmi, DIB_RGB_COLORS, &pOrigBits, nullptr, 0);
    g_selDimBmp  = CreateDIBSection(hdcScreen, &bmi, DIB_RGB_COLORS, &pDimBits, nullptr, 0);

    if (g_selOrigBmp && g_selDimBmp && pOrigBits && pDimBits) {
        g_selOrigOld = static_cast<HBITMAP>(SelectObject(g_selOrigDC, g_selOrigBmp));
        g_selDimOld  = static_cast<HBITMAP>(SelectObject(g_selDimDC, g_selDimBmp));

        BitBlt(g_selOrigDC, 0, 0, g_virtW, g_virtH, hdcScreen, g_virtX, g_virtY, SRCCOPY);
        GdiFlush();

        const size_t count = static_cast<size_t>(g_virtW) * static_cast<size_t>(g_virtH);
        const UINT32* src = static_cast<const UINT32*>(pOrigBits);
        UINT32* dst = static_cast<UINT32*>(pDimBits);
        for (size_t i = 0; i < count; ++i) {
            UINT32 px = src[i];
            UINT32 r = ((px >> 16) & 0xFF) * 110 >> 8;
            UINT32 g = ((px >> 8)  & 0xFF) * 110 >> 8;
            UINT32 b = (px & 0xFF) * 110 >> 8;
            dst[i] = (r << 16) | (g << 8) | b;
        }
    }
    ReleaseDC(nullptr, hdcScreen);

    g_selMouseDown = false;
    g_selDragging  = false;
    GetCursorPos(&g_selCurrPt);
    g_selStartPt = g_selCurrPt;
    UpdateHoverSnapWindow(g_selCurrPt);

    SetWindowPos(g_hwndSelector, HWND_TOPMOST, g_virtX, g_virtY, g_virtW, g_virtH, SWP_SHOWWINDOW);
    SetForegroundWindow(g_hwndSelector);
    SetFocus(g_hwndSelector);
    InvalidateRect(g_hwndSelector, nullptr, FALSE);
}

static void EndRegionSelection(bool accepted, RECT chosenScreenRect) {
    ShowWindow(g_hwndSelector, SW_HIDE);
    FreeSelectorBitmaps();

    g_state.store(STATE_IDLE);
    ShowWindow(g_hwndMain, SW_SHOW);

    if (accepted) {
        g_captureRect = ClampEvenRect(chosenScreenRect);
        g_hasRegion = true;
        PositionToolbarNearSelection();
        UpdateBorderWindow();
        if (g_autoStartAfterSelect) {
            g_autoStartAfterSelect = false;
            StartRecording();
            return;
        }
    } else {
        g_autoStartAfterSelect = false;
        UpdateBorderWindow();
    }

    SetForegroundWindow(g_hwndMain);
    InvalidateRect(g_hwndMain, nullptr, FALSE);
}

static void DrawSelectorLoupe(HDC memDC, UINT dpi, int cw, int ch, int curLocalX, int curLocalY,
                              bool hasTarget, RECT targetScreenRect) {
    if (!g_selOrigDC) return;

    int loupeSize = Scale(116, dpi);
    int infoH     = Scale(44, dpi);
    int totalH    = loupeSize + infoH;
    int offset    = Scale(22, dpi);

    int lx = curLocalX + offset;
    int ly = curLocalY + offset;
    if (lx + loupeSize > cw - 12) lx = curLocalX - loupeSize - offset;
    if (ly + totalH > ch - 12)    ly = curLocalY - totalH - offset;
    lx = (std::max)(8, lx);
    ly = (std::max)(8, ly);

    // 4x Zoom sample around cursor
    int srcSpan = 29;
    int srcX = (std::max)(0, (std::min)(curLocalX - srcSpan / 2, cw - srcSpan));
    int srcY = (std::max)(0, (std::min)(curLocalY - srcSpan / 2, ch - srcSpan));

    SetStretchBltMode(memDC, COLORONCOLOR);
    StretchBlt(memDC, lx, ly, loupeSize, loupeSize, g_selOrigDC, srcX, srcY, srcSpan, srcSpan, SRCCOPY);

    // Crosshair inside loupe
    HPEN crossPen = CreatePen(PS_SOLID, 1, RGB(56, 189, 248));
    HGDIOBJ oldP = SelectObject(memDC, crossPen);
    MoveToEx(memDC, lx + loupeSize / 2, ly, nullptr);
    LineTo(memDC, lx + loupeSize / 2, ly + loupeSize);
    MoveToEx(memDC, lx, ly + loupeSize / 2, nullptr);
    LineTo(memDC, lx + loupeSize, ly + loupeSize / 2);
    SelectObject(memDC, oldP);
    DeleteObject(crossPen);

    // Info panel under loupe
    RECT infoRc = {lx, ly + loupeSize, lx + loupeSize, ly + totalH};
    HBRUSH infoBr = CreateSolidBrush(RGB(17, 20, 28));
    FillRect(memDC, &infoRc, infoBr);
    DeleteObject(infoBr);

    HPEN framePen = CreatePen(PS_SOLID, 1, RGB(56, 189, 248));
    HGDIOBJ op2 = SelectObject(memDC, framePen);
    HGDIOBJ ob2 = SelectObject(memDC, GetStockObject(HOLLOW_BRUSH));
    Rectangle(memDC, lx, ly, lx + loupeSize, ly + totalH);
    SelectObject(memDC, ob2);
    SelectObject(memDC, op2);
    DeleteObject(framePen);

    HFONT hFont = CreateFontW(-Scale(11, dpi), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ oldF = SelectObject(memDC, hFont);
    SetBkMode(memDC, TRANSPARENT);

    wchar_t line1[48], line2[48];
    std::swprintf(line1, 48, L"XY (%d, %d)", g_selCurrPt.x, g_selCurrPt.y);
    if (hasTarget) {
        std::swprintf(line2, 48, L"%ld × %ld px",
                      targetScreenRect.right - targetScreenRect.left,
                      targetScreenRect.bottom - targetScreenRect.top);
    } else {
        std::wcsncpy(line2, TR(L"拖动框选 / 单击窗口", L"Drag or Click Window"), 47);
    }

    RECT r1 = {lx + 4, ly + loupeSize + 3, lx + loupeSize - 4, ly + loupeSize + infoH / 2 + 1};
    RECT r2 = {lx + 4, ly + loupeSize + infoH / 2, lx + loupeSize - 4, ly + totalH - 3};
    SetTextColor(memDC, RGB(148, 163, 184));
    DrawTextW(memDC, line1, -1, &r1, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SetTextColor(memDC, RGB(125, 211, 252));
    DrawTextW(memDC, line2, -1, &r2, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SelectObject(memDC, oldF);
    DeleteObject(hFont);
}

static LRESULT CALLBACK SelectorWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(nullptr, IDC_CROSS));
        return TRUE;

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            RECT dummy = {};
            EndRegionSelection(false, dummy);
            return 0;
        } else if (wParam == VK_SPACE || wParam == 'F') {
            // Space / F = Instant Full Current Monitor capture
            HMONITOR hMon = MonitorFromPoint(g_selCurrPt, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi = {};
            mi.cbSize = sizeof(mi);
            if (GetMonitorInfoW(hMon, &mi)) {
                EndRegionSelection(true, mi.rcMonitor);
                return 0;
            }
        }
        break;

    case WM_RBUTTONDOWN: {
        RECT dummy = {};
        EndRegionSelection(false, dummy);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        g_selMouseDown = true;
        g_selDragging  = false;
        g_selStartPt.x = GET_X_LPARAM(lParam) + g_virtX;
        g_selStartPt.y = GET_Y_LPARAM(lParam) + g_virtY;
        g_selCurrPt = g_selStartPt;
        SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_MOUSEMOVE: {
        g_selCurrPt.x = GET_X_LPARAM(lParam) + g_virtX;
        g_selCurrPt.y = GET_Y_LPARAM(lParam) + g_virtY;
        if (g_selMouseDown) {
            if (std::abs(g_selCurrPt.x - g_selStartPt.x) > 5 ||
                std::abs(g_selCurrPt.y - g_selStartPt.y) > 5) {
                g_selDragging = true;
            }
        } else {
            UpdateHoverSnapWindow(g_selCurrPt);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_LBUTTONUP: {
        if (g_selMouseDown) {
            g_selMouseDown = false;
            ReleaseCapture();
            g_selCurrPt.x = GET_X_LPARAM(lParam) + g_virtX;
            g_selCurrPt.y = GET_Y_LPARAM(lParam) + g_virtY;

            if (g_selDragging) {
                g_selDragging = false;
                RECT r = NormalizeSelectionRect(g_selStartPt, g_selCurrPt);
                if ((r.right - r.left) >= 64 && (r.bottom - r.top) >= 64) {
                    EndRegionSelection(true, r);
                } else {
                    UpdateHoverSnapWindow(g_selCurrPt);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            } else if (g_hasHoverWindow) {
                // Single click snaps directly to hovered window
                EndRegionSelection(true, g_hoverWindowRect);
            }
        }
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        RECT rcClient;
        GetClientRect(hwnd, &rcClient);
        int cw = rcClient.right - rcClient.left;
        int ch = rcClient.bottom - rcClient.top;

        HDC memDC = CreateCompatibleDC(hdc);
        HBITMAP memBmp = CreateCompatibleBitmap(hdc, cw, ch);
        HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

        if (g_selDimDC) {
            BitBlt(memDC, 0, 0, cw, ch, g_selDimDC, 0, 0, SRCCOPY);
        }

        UINT dpi = GetWindowDpiCompat(hwnd);
        HFONT hFont = CreateFontW(-Scale(13, dpi), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
        HGDIOBJ oldFont = SelectObject(memDC, hFont);
        SetBkMode(memDC, TRANSPARENT);

        bool hasActiveRect = g_selDragging || (!g_selMouseDown && g_hasHoverWindow);
        RECT rScreen = g_selDragging
            ? NormalizeSelectionRect(g_selStartPt, g_selCurrPt)
            : g_hoverWindowRect;

        if (hasActiveRect) {
            RECT rLocal = {
                rScreen.left - g_virtX,
                rScreen.top - g_virtY,
                rScreen.right - g_virtX,
                rScreen.bottom - g_virtY
            };
            int rw = rLocal.right - rLocal.left;
            int rh = rLocal.bottom - rLocal.top;

            if (rw > 0 && rh > 0 && g_selOrigDC) {
                BitBlt(memDC, rLocal.left, rLocal.top, rw, rh, g_selOrigDC, rLocal.left, rLocal.top, SRCCOPY);
            }

            COLORREF accent = g_selDragging ? RGB(56, 189, 248) : RGB(52, 211, 153);
            HPEN hPen = CreatePen(PS_SOLID, 2, accent);
            HGDIOBJ oldPen = SelectObject(memDC, hPen);
            HGDIOBJ oldBr = SelectObject(memDC, GetStockObject(HOLLOW_BRUSH));
            Rectangle(memDC, rLocal.left, rLocal.top, rLocal.right, rLocal.bottom);
            SelectObject(memDC, oldBr);
            SelectObject(memDC, oldPen);
            DeleteObject(hPen);

            HBRUSH hHandleBr = CreateSolidBrush(accent);
            int hs = Scale(4, dpi);
            POINT corners[4] = {
                {rLocal.left, rLocal.top},
                {rLocal.right, rLocal.top},
                {rLocal.left, rLocal.bottom},
                {rLocal.right, rLocal.bottom}
            };
            for (const auto& pt : corners) {
                RECT hc = {pt.x - hs, pt.y - hs, pt.x + hs, pt.y + hs};
                FillRect(memDC, &hc, hHandleBr);
            }
            DeleteObject(hHandleBr);

            wchar_t dimBuf[128];
            if (!g_selDragging) {
                std::swprintf(dimBuf, 128,
                              TR(L"窗口吸附 %d × %d  (单击选中 / 拖动自由框选)",
                                 L"Window Snap %d × %d  (Click to lock / Drag custom)"),
                              rw, rh);
            } else if (rw < 64 || rh < 64) {
                std::swprintf(dimBuf, 128, TR(L"%d × %d  (最小 64×64)", L"%d × %d  (Min 64×64)"), rw, rh);
            } else {
                std::swprintf(dimBuf, 128, L"%d × %d px", rw, rh);
            }

            SIZE sz = {};
            GetTextExtentPoint32W(memDC, dimBuf, static_cast<int>(std::wcslen(dimBuf)), &sz);
            int padX = Scale(10, dpi), padY = Scale(5, dpi);
            int bx = rLocal.left;
            int by = rLocal.top - sz.cy - padY * 2 - Scale(6, dpi);
            if (by < 8) by = rLocal.top + Scale(8, dpi);
            RECT badge = {bx, by, bx + sz.cx + padX * 2, by + sz.cy + padY * 2};

            HBRUSH badgeBr = CreateSolidBrush(RGB(17, 20, 28));
            FillRect(memDC, &badge, badgeBr);
            DeleteObject(badgeBr);

            SetTextColor(memDC, RGB(241, 245, 249));
            DrawTextW(memDC, dimBuf, -1, &badge, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        if (!g_selDragging) {
            const wchar_t* tip = TR(
                L"单击直接选中高亮窗口  ·  按住拖动自由框选  ·  空格键全屏  ·  右键/ESC 取消",
                L"Click to snap window  ·  Drag for custom region  ·  Space for fullscreen  ·  Right-click/ESC to cancel");
            SIZE sz = {};
            GetTextExtentPoint32W(memDC, tip, static_cast<int>(std::wcslen(tip)), &sz);
            int padX = Scale(18, dpi), padY = Scale(9, dpi);
            int cx = (GetSystemMetrics(SM_CXSCREEN) - (sz.cx + padX * 2)) / 2 - g_virtX;
            int cy = Scale(30, dpi) - g_virtY;
            RECT tipRc = {cx, cy, cx + sz.cx + padX * 2, cy + sz.cy + padY * 2};

            HBRUSH tipBr = CreateSolidBrush(RGB(18, 21, 30));
            FillRect(memDC, &tipRc, tipBr);
            DeleteObject(tipBr);

            HPEN tipBorder = CreatePen(PS_SOLID, 1, RGB(56, 189, 248));
            HGDIOBJ op2 = SelectObject(memDC, tipBorder);
            HGDIOBJ ob2 = SelectObject(memDC, GetStockObject(HOLLOW_BRUSH));
            Rectangle(memDC, tipRc.left, tipRc.top, tipRc.right, tipRc.bottom);
            SelectObject(memDC, ob2);
            SelectObject(memDC, op2);
            DeleteObject(tipBorder);

            SetTextColor(memDC, RGB(241, 245, 249));
            DrawTextW(memDC, tip, -1, &tipRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        DrawSelectorLoupe(memDC, dpi, cw, ch, g_selCurrPt.x - g_virtX, g_selCurrPt.y - g_virtY,
                          hasActiveRect, rScreen);

        SelectObject(memDC, oldFont);
        DeleteObject(hFont);

        BitBlt(hdc, 0, 0, cw, ch, memDC, 0, 0, SRCCOPY);
        SelectObject(memDC, oldBmp);
        DeleteObject(memBmp);
        DeleteDC(memDC);

        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------------- Hollow Click-Through Recording Frame ----------------

static LRESULT CALLBACK BorderWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_NCHITTEST:
        return HTTRANSPARENT;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);

        HBRUSH keyBr = CreateSolidBrush(RGB(255, 0, 255));
        FillRect(hdc, &rc, keyBr);
        DeleteObject(keyBr);

        int st = g_state.load();
        COLORREF borderCol = RGB(16, 185, 129);
        if (st == STATE_RECORDING) {
            borderCol = g_pulseOn ? RGB(239, 68, 68) : RGB(180, 36, 36);
        } else if (st == STATE_PAUSED) {
            borderCol = RGB(245, 158, 11);
        }

        HBRUSH frameBr = CreateSolidBrush(borderCol);
        RECT topBar    = {0, 0, rc.right, 2};
        RECT bottomBar = {0, rc.bottom - 2, rc.right, rc.bottom};
        RECT leftBar   = {0, 0, 2, rc.bottom};
        RECT rightBar  = {rc.right - 2, 0, rc.right, rc.bottom};
        FillRect(hdc, &topBar, frameBr);
        FillRect(hdc, &bottomBar, frameBr);
        FillRect(hdc, &leftBar, frameBr);
        FillRect(hdc, &rightBar, frameBr);
        DeleteObject(frameBr);

        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------------- Anti-Aliased GDI+ Floating Control Bar ----------------

static void AddRoundedRectPath(Gdiplus::GraphicsPath& path, Gdiplus::RectF r, float rad) {
    float d = rad * 2.0f;
    if (d > r.Width)  d = r.Width;
    if (d > r.Height) d = r.Height;
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

static void DrawSmoothPill(Gdiplus::Graphics& g, const RECT& rc, float radius,
                           Gdiplus::Color fillCol, Gdiplus::Color borderCol) {
    Gdiplus::RectF rf(static_cast<float>(rc.left) + 0.5f,
                      static_cast<float>(rc.top) + 0.5f,
                      static_cast<float>(rc.right - rc.left) - 1.0f,
                      static_cast<float>(rc.bottom - rc.top) - 1.0f);
    Gdiplus::GraphicsPath path;
    AddRoundedRectPath(path, rf, radius);
    Gdiplus::SolidBrush br(fillCol);
    Gdiplus::Pen pen(borderCol, 1.0f);
    g.FillPath(&br, &path);
    g.DrawPath(&pen, &path);
}

static ButtonId HitTestButtons(POINT pt) {
    for (int i = 0; i < g_buttonCount; ++i) {
        if (PtInRect(&g_buttons[i].rc, pt)) {
            return g_buttons[i].id;
        }
    }
    return BTN_NONE;
}

static void LayoutToolbarButtons(HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    UINT dpi = GetWindowDpiCompat(hwnd);
    int h = rc.bottom - rc.top;
    int padY = Scale(10, dpi);
    int top = padY;
    int bot = h - padY;
    int gap = Scale(6, dpi);

    g_buttonCount = 0;
    auto addBtn = [&](ButtonId id, int x1, int x2) {
        g_buttons[g_buttonCount++] = {id, {x1, top, x2, bot}};
    };

    int x = Scale(g_isEnglish ? 88 : 78, dpi);

    int wSelect = Scale(68, dpi);
    addBtn(BTN_SELECT, x, x + wSelect);
    x += wSelect + gap;

    int wRec = Scale(72, dpi);
    addBtn(BTN_RECORD, x, x + wRec);
    x += wRec + gap;

    int st = g_state.load();
    if (st == STATE_RECORDING || st == STATE_PAUSED) {
        int wPause = Scale(62, dpi);
        addBtn(BTN_PAUSE, x, x + wPause);
        x += wPause + gap;
    }

    int rx = rc.right - Scale(10, dpi);
    int wWinBtn = Scale(28, dpi);

    addBtn(BTN_CLOSE, rx - wWinBtn, rx);
    rx -= wWinBtn + Scale(4, dpi);

    addBtn(BTN_MIN, rx - wWinBtn, rx);
    rx -= wWinBtn + Scale(6, dpi);

    int wFolder = Scale(46, dpi);
    addBtn(BTN_FOLDER, rx - wFolder, rx);
    rx -= wFolder + gap;

    int wCursor = Scale(58, dpi);
    addBtn(BTN_CURSOR, rx - wCursor, rx);
    rx -= wCursor + gap;

    int wAudio = Scale(68, dpi);
    addBtn(BTN_AUDIO, rx - wAudio, rx);
    rx -= wAudio + gap;

    int wFps = Scale(48, dpi);
    addBtn(BTN_FPS, rx - wFps, rx);
    rx -= wFps + gap;

    if (rx > x + Scale(16, dpi)) {
        addBtn(BTN_STATUS, x + Scale(4, dpi), rx);
    }
}

static void PaintToolbar(HWND hwnd, HDC hdc) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int cw = rc.right - rc.left;
    int ch = rc.bottom - rc.top;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, cw, ch);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    Gdiplus::Graphics g(memDC);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    Gdiplus::SolidBrush bgBr(Gdiplus::Color(255, 21, 24, 33));
    g.FillRectangle(&bgBr, 0, 0, cw, ch);

    Gdiplus::Pen framePen(Gdiplus::Color(255, 48, 55, 74), 1.0f);
    g.DrawRectangle(&framePen, 0, 0, cw - 1, ch - 1);

    UINT dpi = GetWindowDpiCompat(hwnd);
    LayoutToolbarButtons(hwnd);

    // Anti-aliased brand status LED
    float dotR = static_cast<float>(Scale(4, dpi));
    float dotCx = static_cast<float>(Scale(16, dpi));
    float dotCy = ch * 0.5f;
    int st = g_state.load();
    Gdiplus::Color dotCol = (st == STATE_RECORDING)
        ? (g_pulseOn ? Gdiplus::Color(255, 239, 68, 68) : Gdiplus::Color(255, 130, 32, 32))
        : (st == STATE_PAUSED) ? Gdiplus::Color(255, 245, 158, 11)
        : g_hasRegion          ? Gdiplus::Color(255, 16, 185, 129)
                               : Gdiplus::Color(255, 100, 116, 139);
    Gdiplus::SolidBrush dotBr(dotCol);
    g.FillEllipse(&dotBr, dotCx - dotR, dotCy - dotR, dotR * 2.0f, dotR * 2.0f);

    HFONT fontBrand = CreateFontW(-Scale(14, dpi), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    HFONT fontBtn   = CreateFontW(-Scale(12, dpi), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
    HFONT fontMono  = CreateFontW(-Scale(12, dpi), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    SetBkMode(memDC, TRANSPARENT);
    HGDIOBJ oldFont = SelectObject(memDC, fontBrand);
    SetTextColor(memDC, RGB(241, 245, 249));
    RECT rcBrand = {Scale(26, dpi), 0, Scale(g_isEnglish ? 86 : 76, dpi), ch};
    DrawTextW(memDC, TR(L"轻录屏", L"LiteSnap"), -1, &rcBrand, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    SelectObject(memDC, fontBtn);
    float rad = static_cast<float>(Scale(8, dpi));
    bool isBusy = (st == STATE_RECORDING || st == STATE_PAUSED);

    for (int i = 0; i < g_buttonCount; ++i) {
        ButtonId id = g_buttons[i].id;
        RECT brc = g_buttons[i].rc;
        bool hov = (g_hoverBtn == id);

        if (id == BTN_STATUS) {
            SelectObject(memDC, fontMono);
            std::wstring statusText;
            COLORREF statusCol = RGB(148, 163, 184);

            if (isBusy) {
                LONGLONG sec = g_elapsedMs.load() / 1000LL;
                int mm = static_cast<int>(sec / 60);
                int ss = static_cast<int>(sec % 60);
                wchar_t tbuf[64];
                if (st == STATE_PAUSED) {
                    std::swprintf(tbuf, 64, TR(L"暂停 %02d:%02d", L"Paused %02d:%02d"), mm, ss);
                    statusCol = RGB(251, 191, 36);
                } else {
                    int rw = g_captureRect.right - g_captureRect.left;
                    int rh = g_captureRect.bottom - g_captureRect.top;
                    std::swprintf(tbuf, 64, L"%02d:%02d · %d×%d", mm, ss, rw, rh);
                    statusCol = RGB(248, 250, 252);
                }
                statusText = tbuf;
            } else if (!g_statusNotice.empty() && GetTickCount64() < g_noticeExpireTick) {
                statusText = g_statusNotice;
                statusCol = hov ? RGB(125, 211, 252) : RGB(52, 211, 153);
            } else if (g_hasRegion) {
                wchar_t dbuf[64];
                std::swprintf(dbuf, 64, L"%ld × %ld",
                              g_captureRect.right - g_captureRect.left,
                              g_captureRect.bottom - g_captureRect.top);
                statusText = dbuf;
                statusCol = RGB(203, 213, 225);
            } else {
                statusText = TR(L"未选区 (F8/F9)", L"Select (F8/F9)");
                statusCol = RGB(120, 132, 152);
            }

            SetTextColor(memDC, statusCol);
            DrawTextW(memDC, statusText.c_str(), -1, &brc,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            SelectObject(memDC, fontBtn);
            continue;
        }

        Gdiplus::Color fill(255, 34, 39, 53);
        Gdiplus::Color border(255, 55, 63, 84);
        COLORREF textCol = RGB(226, 232, 240);
        std::wstring label;

        switch (id) {
        case BTN_SELECT:
            label = g_hasRegion ? TR(L"重选", L"Resel") : TR(L"框选", L"Select");
            if (isBusy) {
                fill = Gdiplus::Color(255, 26, 29, 40);
                border = Gdiplus::Color(255, 38, 43, 56);
                textCol = RGB(90, 100, 118);
            } else if (hov) {
                fill = Gdiplus::Color(255, 48, 55, 75);
                border = Gdiplus::Color(255, 82, 95, 126);
            }
            break;

        case BTN_RECORD:
            if (isBusy) {
                label = TR(L"■ 结束", L"■ Stop");
                fill = hov ? Gdiplus::Color(255, 225, 40, 48) : Gdiplus::Color(255, 196, 34, 42);
                border = Gdiplus::Color(255, 248, 113, 113);
                textCol = RGB(255, 255, 255);
            } else {
                label = TR(L"● 录制", L"● Rec");
                fill = hov ? Gdiplus::Color(255, 239, 68, 68) : Gdiplus::Color(255, 216, 48, 56);
                border = Gdiplus::Color(255, 248, 113, 113);
                textCol = RGB(255, 255, 255);
            }
            break;

        case BTN_PAUSE:
            label = (st == STATE_PAUSED) ? TR(L"▶ 继续", L"▶ Cont") : TR(L"❚❚ 暂停", L"❚❚ Pause");
            if (st == STATE_PAUSED) {
                fill = hov ? Gdiplus::Color(255, 217, 119, 6) : Gdiplus::Color(255, 180, 95, 8);
                border = Gdiplus::Color(255, 251, 191, 36);
                textCol = RGB(255, 255, 255);
            } else if (hov) {
                fill = Gdiplus::Color(255, 48, 55, 75);
            }
            break;

        case BTN_FPS: {
            wchar_t fbuf[16];
            std::swprintf(fbuf, 16, TR(L"%d帧", L"%dfps"), g_fps.load());
            label = fbuf;
            if (isBusy) {
                textCol = RGB(100, 110, 128);
            } else if (hov) {
                fill = Gdiplus::Color(255, 48, 55, 75);
            }
            break;
        }

        case BTN_AUDIO: {
            int am = g_audioMode.load();
            label = (am == AUDIO_SYSTEM) ? TR(L"音:系统", L"Aud:Sys")
                  : (am == AUDIO_MIC)    ? TR(L"音:麦克", L"Aud:Mic")
                                         : TR(L"音:静音", L"Aud:Off");
            if (isBusy) {
                textCol = RGB(100, 110, 128);
            } else {
                if (am != AUDIO_OFF) {
                    border = hov ? Gdiplus::Color(255, 52, 211, 153) : Gdiplus::Color(255, 34, 118, 92);
                    textCol = RGB(167, 243, 208);
                } else {
                    textCol = RGB(130, 140, 160);
                }
                if (hov) fill = Gdiplus::Color(255, 48, 55, 75);
            }
            break;
        }

        case BTN_CURSOR:
            label = g_drawCursor.load() ? TR(L"光标:开", L"Cur:On") : TR(L"光标:关", L"Cur:Off");
            if (g_drawCursor.load()) {
                border = hov ? Gdiplus::Color(255, 56, 189, 248) : Gdiplus::Color(255, 44, 96, 134);
                textCol = RGB(186, 230, 253);
            } else {
                textCol = RGB(130, 140, 160);
            }
            if (hov) fill = Gdiplus::Color(255, 48, 55, 75);
            break;

        case BTN_FOLDER:
            label = TR(L"目录", L"Open");
            if (hov) fill = Gdiplus::Color(255, 48, 55, 75);
            break;

        case BTN_MIN:
            label = L"—";
            fill = hov ? Gdiplus::Color(255, 45, 51, 68) : Gdiplus::Color(0, 21, 24, 33);
            border = hov ? Gdiplus::Color(255, 65, 74, 96) : Gdiplus::Color(0, 21, 24, 33);
            textCol = RGB(175, 185, 205);
            break;

        case BTN_CLOSE:
            label = L"×";
            fill = hov ? Gdiplus::Color(255, 215, 45, 55) : Gdiplus::Color(0, 21, 24, 33);
            border = hov ? Gdiplus::Color(255, 238, 78, 88) : Gdiplus::Color(0, 21, 24, 33);
            textCol = hov ? RGB(255, 255, 255) : RGB(175, 185, 205);
            break;

        default:
            break;
        }

        if (fill.GetAlpha() > 0) {
            DrawSmoothPill(g, brc, rad, fill, border);
        }
        SetTextColor(memDC, textCol);
        DrawTextW(memDC, label.c_str(), -1, &brc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    SelectObject(memDC, oldFont);
    DeleteObject(fontBrand);
    DeleteObject(fontBtn);
    DeleteObject(fontMono);

    BitBlt(hdc, 0, 0, cw, ch, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

// ---------------- Context Menu & Button Actions ----------------

static void ShowAppContextMenu(HWND hwnd) {
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;

    int st = g_state.load();
    bool isBusy = (st == STATE_RECORDING || st == STATE_PAUSED);
    bool hasFile = false;
    {
        std::lock_guard<std::mutex> lk(g_pathMutex);
        hasFile = !g_lastSavedFile.empty() && GetFileAttributesW(g_lastSavedFile.c_str()) != INVALID_FILE_ATTRIBUTES;
    }

    if (!IsWindowVisible(g_hwndMain)) {
        AppendMenuW(hMenu, MF_STRING, IDM_SHOW_BAR, TR(L"显示主悬浮条", L"Show Floating Toolbar"));
        AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    }

    AppendMenuW(hMenu, MF_STRING, IDM_START_STOP,
                isBusy ? TR(L"结束并保存录屏\tF9", L"Stop & Save Recording\tF9")
                       : TR(L"开始区域录屏\tF9", L"Start Recording\tF9"));
    AppendMenuW(hMenu, MF_STRING | (isBusy ? MF_GRAYED : 0), IDM_RESELECT,
                TR(L"框选 / 重选区域\tF8", L"Select / Reselect Region\tF8"));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);

    AppendMenuW(hMenu, MF_STRING | (hasFile ? 0 : MF_GRAYED), IDM_COPY_LAST,
                TR(L"复制最新视频 (可 Ctrl+V 粘贴到微信/QQ)", L"Copy Latest MP4 to Clipboard (Ctrl+V anywhere)"));
    AppendMenuW(hMenu, MF_STRING, IDM_OPEN_DIR, TR(L"打开录屏保存目录", L"Open Recordings Folder"));
    AppendMenuW(hMenu, MF_STRING | (isBusy ? MF_GRAYED : 0), IDM_CHANGE_DIR,
                TR(L"更改保存目录...", L"Change Output Folder..."));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);

    AppendMenuW(hMenu, MF_STRING | (g_autoCopyClip ? MF_CHECKED : 0),
                IDM_TOGGLE_AUTOCOPY, TR(L"录制完成自动复制视频到剪贴板", L"Auto-Copy MP4 to Clipboard on Stop"));
    AppendMenuW(hMenu, MF_STRING | (g_autoHideBar ? MF_CHECKED : 0),
                IDM_TOGGLE_AUTOHIDE, TR(L"录制时自动隐藏悬浮条到托盘", L"Auto-Hide Toolbar to Tray While Recording"));
    AppendMenuW(hMenu, MF_STRING | (g_highBitrate.load() ? MF_CHECKED : 0) | (isBusy ? MF_GRAYED : 0),
                IDM_TOGGLE_HIGHBITRATE, TR(L"超清高码率模式 (更锐利文字细节)", L"High-Bitrate Crisp Mode"));
    AppendMenuW(hMenu, MF_STRING, IDM_TOGGLE_LANG,
                TR(L"Language: Switch to English", L"语言 (Language): 切换至简体中文"));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);

    AppendMenuW(hMenu, MF_STRING, IDM_EXIT_APP, TR(L"退出 轻录屏", L"Quit LiteSnapRec"));

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(hMenu);
}

static void HandleButtonClick(HWND hwnd, ButtonId id) {
    int st = g_state.load();
    bool isBusy = (st == STATE_RECORDING || st == STATE_PAUSED);

    switch (id) {
    case BTN_SELECT:
        if (!isBusy) BeginRegionSelection(false);
        break;

    case BTN_RECORD:
        if (isBusy) {
            StopRecording(false);
        } else if (!g_hasRegion) {
            BeginRegionSelection(true);
        } else {
            StartRecording();
        }
        break;

    case BTN_PAUSE:
        if (isBusy) TogglePauseRecording();
        break;

    case BTN_FPS:
        if (!isBusy) {
            int cur = g_fps.load();
            int next = (cur == 24) ? 30 : (cur == 30) ? 60 : 24;
            g_fps.store(next);
            SaveSettings();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        break;

    case BTN_AUDIO:
        if (!isBusy) {
            int cur = g_audioMode.load();
            int next = (cur == AUDIO_SYSTEM) ? AUDIO_MIC : (cur == AUDIO_MIC) ? AUDIO_OFF : AUDIO_SYSTEM;
            g_audioMode.store(next);
            SaveSettings();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        break;

    case BTN_CURSOR:
        g_drawCursor.store(!g_drawCursor.load());
        SaveSettings();
        InvalidateRect(hwnd, nullptr, FALSE);
        break;

    case BTN_FOLDER:
        OpenOutputFolder(true);
        break;

    case BTN_STATUS:
        if (!isBusy && !g_lastSavedFile.empty()) {
            OpenOutputFolder(true);
        }
        break;

    case BTN_MIN:
        ShowWindow(hwnd, SW_MINIMIZE);
        break;

    case BTN_CLOSE:
        DestroyWindow(hwnd);
        break;

    default:
        break;
    }
}

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        DWORD corner = DWMWCP_ROUND;
        DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
        COLORREF borderCol = RGB(48, 55, 74);
        DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &borderCol, sizeof(borderCol));

        RegisterHotKey(hwnd, HOTKEY_SELECT, 0, VK_F8);
        RegisterHotKey(hwnd, HOTKEY_RECORD, 0, VK_F9);
        RegisterHotKey(hwnd, HOTKEY_PAUSE,  0, VK_F10);
        SetTimer(hwnd, TIMER_UI_TICK, 500, nullptr);
        InitTrayIcon(hwnd);
        return 0;
    }

    case WM_DPICHANGED: {
        const RECT* prcNew = reinterpret_cast<const RECT*>(lParam);
        if (prcNew) {
            SetWindowPos(hwnd, nullptr, prcNew->left, prcNew->top,
                         prcNew->right - prcNew->left, prcNew->bottom - prcNew->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }

    case WM_TIMER:
        if (wParam == TIMER_UI_TICK) {
            int st = g_state.load();
            if (st == STATE_RECORDING || st == STATE_PAUSED) {
                g_pulseOn = !g_pulseOn;
                if (g_hwndBorder) InvalidateRect(g_hwndBorder, nullptr, FALSE);
                if (IsWindowVisible(hwnd)) InvalidateRect(hwnd, nullptr, FALSE);
            } else if (!g_statusNotice.empty() && GetTickCount64() >= g_noticeExpireTick) {
                g_statusNotice.clear();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;

    case WM_HOTKEY:
        if (wParam == HOTKEY_SELECT) {
            HandleButtonClick(hwnd, BTN_SELECT);
        } else if (wParam == HOTKEY_RECORD) {
            HandleButtonClick(hwnd, BTN_RECORD);
        } else if (wParam == HOTKEY_PAUSE) {
            HandleButtonClick(hwnd, BTN_PAUSE);
        }
        return 0;

    case WM_APP_TRAYICON:
        if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
            int st = g_state.load();
            if ((st == STATE_RECORDING || st == STATE_PAUSED) && g_autoHideBar) {
                StopRecording(false);
            } else {
                ShowWindow(hwnd, SW_SHOW);
                ShowWindow(hwnd, SW_RESTORE);
                SetForegroundWindow(hwnd);
            }
        } else if (lParam == WM_RBUTTONUP) {
            ShowAppContextMenu(hwnd);
        }
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDM_SHOW_BAR:
            ShowWindow(hwnd, SW_SHOW);
            ShowWindow(hwnd, SW_RESTORE);
            SetForegroundWindow(hwnd);
            break;
        case IDM_START_STOP:
            HandleButtonClick(hwnd, BTN_RECORD);
            break;
        case IDM_RESELECT:
            HandleButtonClick(hwnd, BTN_SELECT);
            break;
        case IDM_COPY_LAST: {
            std::wstring latest;
            {
                std::lock_guard<std::mutex> lk(g_pathMutex);
                latest = g_lastSavedFile;
            }
            if (CopyFileToClipboard(hwnd, latest)) {
                g_statusNotice = TR(L"✓ 已复制视频 (可 Ctrl+V)", L"✓ Copied MP4 (Ctrl+V)");
                g_noticeExpireTick = GetTickCount64() + 5000;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            break;
        }
        case IDM_OPEN_DIR:
            OpenOutputFolder(true);
            break;
        case IDM_CHANGE_DIR:
            ChooseOutputDirectory(hwnd);
            break;
        case IDM_TOGGLE_AUTOCOPY:
            g_autoCopyClip = !g_autoCopyClip;
            SaveSettings();
            break;
        case IDM_TOGGLE_AUTOHIDE:
            g_autoHideBar = !g_autoHideBar;
            SaveSettings();
            break;
        case IDM_TOGGLE_HIGHBITRATE:
            g_highBitrate.store(!g_highBitrate.load());
            SaveSettings();
            break;
        case IDM_TOGGLE_LANG:
            g_isEnglish = !g_isEnglish;
            g_langPref = g_isEnglish ? 1 : 0;
            SaveSettings();
            SetWindowTextW(hwnd, TR(L"轻录屏", L"LiteSnapRec"));
            UpdateTrayTooltip();
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        case IDM_EXIT_APP:
            DestroyWindow(hwnd);
            break;
        }
        return 0;

    case WM_CONTEXTMENU:
    case WM_RBUTTONUP:
        ShowAppContextMenu(hwnd);
        return 0;

    case WM_MOUSEMOVE: {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        LayoutToolbarButtons(hwnd);
        ButtonId hit = HitTestButtons(pt);
        if (hit != g_hoverBtn) {
            g_hoverBtn = hit;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        TRACKMOUSEEVENT tme = {};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd;
        TrackMouseEvent(&tme);
        return 0;
    }

    case WM_MOUSELEAVE:
        if (g_hoverBtn != BTN_NONE) {
            g_hoverBtn = BTN_NONE;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;

    case WM_LBUTTONDOWN: {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        LayoutToolbarButtons(hwnd);
        ButtonId hit = HitTestButtons(pt);
        if (hit == BTN_NONE || (hit == BTN_STATUS && g_lastSavedFile.empty())) {
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        }
        g_downBtn = hit;
        SetCapture(hwnd);
        return 0;
    }

    case WM_LBUTTONUP: {
        if (GetCapture() == hwnd) ReleaseCapture();
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        LayoutToolbarButtons(hwnd);
        ButtonId hit = HitTestButtons(pt);
        if (hit != BTN_NONE && hit == g_downBtn) {
            g_downBtn = BTN_NONE;
            HandleButtonClick(hwnd, hit);
        } else {
            g_downBtn = BTN_NONE;
        }
        return 0;
    }

    case WM_APP_REC_STOPPED: {
        if (g_recordThread.joinable()) {
            g_recordThread.join();
        }
        g_state.store(STATE_IDLE);
        SetWindowDisplayAffinity(hwnd, WDA_NONE);
        ShowWindow(hwnd, SW_SHOW);
        UpdateTrayTooltip();

        bool copied = false;
        if (g_autoCopyClip) {
            std::wstring latest;
            {
                std::lock_guard<std::mutex> lk(g_pathMutex);
                latest = g_lastSavedFile;
            }
            copied = CopyFileToClipboard(hwnd, latest);
        }

        g_statusNotice = copied
            ? TR(L"✓ 已保存并复制 (点此查看)", L"✓ Saved & Copied (Click)")
            : TR(L"✓ 已保存 (点击查看)", L"✓ Saved (Click to Open)");
        g_noticeExpireTick = GetTickCount64() + 7000;
        UpdateBorderWindow();
        InvalidateRect(hwnd, nullptr, FALSE);
        TrimWorkingSet();
        return 0;
    }

    case WM_APP_REC_ERROR: {
        if (g_recordThread.joinable()) {
            g_recordThread.join();
        }
        g_state.store(STATE_IDLE);
        SetWindowDisplayAffinity(hwnd, WDA_NONE);
        ShowWindow(hwnd, SW_SHOW);
        UpdateTrayTooltip();
        g_statusNotice = TR(L"录制初始化失败", L"Capture Init Failed");
        g_noticeExpireTick = GetTickCount64() + 5000;
        UpdateBorderWindow();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        PaintToolbar(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_UI_TICK);
        RemoveTrayIcon(hwnd);
        UnregisterHotKey(hwnd, HOTKEY_SELECT);
        UnregisterHotKey(hwnd, HOTKEY_RECORD);
        UnregisterHotKey(hwnd, HOTKEY_PAUSE);
        StopRecording(true);
        if (g_recordThread.joinable()) {
            g_recordThread.join();
        }
        FreeSelectorBitmaps();
        if (g_hwndBorder) DestroyWindow(g_hwndBorder);
        if (g_hwndSelector) DestroyWindow(g_hwndSelector);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// Automated headless self-test (--selftest <out.mp4>)
static int RunSelfTest(const std::wstring& outPath) {
    RECT rc = {100, 100, 500, 360};
    g_stopRequested.store(false);
    g_state.store(STATE_RECORDING);
    std::thread worker(RecordWorker, rc, 30, AUDIO_SYSTEM, false, outPath, nullptr);
    Sleep(800);
    g_stopRequested.store(true);
    worker.join();
    return (GetFileAttributesW(outPath.c_str()) != INVALID_FILE_ATTRIBUTES) ? 0 : 2;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR lpCmdLine, int) {
    g_hInst = hInstance;
    EnablePerMonitorDpi();
    HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    Gdiplus::GdiplusStartupInput gdiplusInput;
    Gdiplus::GdiplusStartup(&g_gdiplusToken, &gdiplusInput, nullptr);

    if (lpCmdLine && std::wcsstr(lpCmdLine, L"--selftest") != nullptr) {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        std::wstring testOut = MakeNewOutputFilePath();
        for (int i = 0; i < argc - 1; ++i) {
            if (std::wcscmp(argv[i], L"--selftest") == 0) {
                testOut = argv[i + 1];
                break;
            }
        }
        if (argv) LocalFree(argv);
        int code = RunSelfTest(testOut);
        Gdiplus::GdiplusShutdown(g_gdiplusToken);
        if (SUCCEEDED(hrCo)) CoUninitialize();
        return code;
    }

    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Local\\LiteSnapRec_SingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(L"LiteSnapRec_Toolbar", nullptr);
        if (existing) {
            ShowWindow(existing, SW_SHOW);
            ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        if (hMutex) CloseHandle(hMutex);
        Gdiplus::GdiplusShutdown(g_gdiplusToken);
        if (SUCCEEDED(hrCo)) CoUninitialize();
        return 0;
    }

    LoadSettings();
    if (lpCmdLine && std::wcsstr(lpCmdLine, L"--lang=en") != nullptr) g_isEnglish = true;
    if (lpCmdLine && std::wcsstr(lpCmdLine, L"--lang=zh") != nullptr) g_isEnglish = false;
    g_hAppIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(1));

    WNDCLASSEXW wcMain = {};
    wcMain.cbSize = sizeof(wcMain);
    wcMain.style = CS_HREDRAW | CS_VREDRAW;
    wcMain.lpfnWndProc = MainWndProc;
    wcMain.hInstance = hInstance;
    wcMain.hIcon = g_hAppIcon;
    wcMain.hIconSm = g_hAppIcon;
    wcMain.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcMain.lpszClassName = L"LiteSnapRec_Toolbar";
    RegisterClassExW(&wcMain);

    WNDCLASSEXW wcBorder = {};
    wcBorder.cbSize = sizeof(wcBorder);
    wcBorder.lpfnWndProc = BorderWndProc;
    wcBorder.hInstance = hInstance;
    wcBorder.lpszClassName = L"LiteSnapRec_Border";
    RegisterClassExW(&wcBorder);

    WNDCLASSEXW wcSel = {};
    wcSel.cbSize = sizeof(wcSel);
    wcSel.lpfnWndProc = SelectorWndProc;
    wcSel.hInstance = hInstance;
    wcSel.hCursor = LoadCursorW(nullptr, IDC_CROSS);
    wcSel.lpszClassName = L"LiteSnapRec_Selector";
    RegisterClassExW(&wcSel);

    UINT dpi = GetWindowDpiCompat(nullptr);
    int barW = Scale(646, dpi);
    int barH = Scale(54, dpi);
    int scrW = GetSystemMetrics(SM_CXSCREEN);
    int startX = (scrW - barW) / 2;
    int startY = Scale(64, dpi);

    g_hwndMain = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_APPWINDOW,
        L"LiteSnapRec_Toolbar",
        TR(L"轻录屏", L"LiteSnapRec"),
        WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX,
        startX, startY, barW, barH,
        nullptr, nullptr, hInstance, nullptr);

    g_hwndBorder = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT,
        L"LiteSnapRec_Border",
        L"",
        WS_POPUP,
        0, 0, 10, 10,
        nullptr, nullptr, hInstance, nullptr);
    SetLayeredWindowAttributes(g_hwndBorder, RGB(255, 0, 255), 0, LWA_COLORKEY);

    g_hwndSelector = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        L"LiteSnapRec_Selector",
        L"",
        WS_POPUP,
        0, 0, 10, 10,
        nullptr, nullptr, hInstance, nullptr);

    ShowWindow(g_hwndMain, SW_SHOW);
    UpdateWindow(g_hwndMain);
    TrimWorkingSet();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (hMutex) CloseHandle(hMutex);
    Gdiplus::GdiplusShutdown(g_gdiplusToken);
    if (SUCCEEDED(hrCo)) CoUninitialize();
    return static_cast<int>(msg.wParam);
}
