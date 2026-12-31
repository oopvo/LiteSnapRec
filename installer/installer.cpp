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

#include <string>
#include <cstring>
#include <cwchar>
#include <cstdio>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif

static constexpr int IDR_PAYLOAD_EXE = 201;

static HINSTANCE g_hInst = nullptr;
static HICON     g_hIcon = nullptr;
static ULONG_PTR g_gdiToken = 0;
static bool      g_isUninstaller = false;
static bool      g_optDesktopShortcut = true;
static bool      g_optLaunchNow = true;
static bool      g_installedDone = false;
static bool      g_isEnglish = false;
static int       g_hoverZone = 0; // 1=primary btn, 2=close, 3=chkDesktop, 4=chkLaunch
static std::wstring g_installDir;
static std::wstring g_statusMsg;

static inline const wchar_t* TR(const wchar_t* zh, const wchar_t* en) {
    return g_isEnglish ? en : zh;
}

static UINT GetDpiCompat(HWND hwnd) {
    typedef UINT(WINAPI* Fn)(HWND);
    static Fn fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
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

static std::wstring GetKnownDir(REFKNOWNFOLDERID rfid) {
    PWSTR psz = nullptr;
    std::wstring out;
    if (SUCCEEDED(SHGetKnownFolderPath(rfid, 0, nullptr, &psz)) && psz) {
        out = psz;
        CoTaskMemFree(psz);
    }
    return out;
}

static bool CreateShellShortcut(const std::wstring& targetExe, const std::wstring& lnkPath,
                                const std::wstring& workDir, const std::wstring& desc) {
    IShellLinkW* psl = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&psl));
    if (FAILED(hr) || !psl) return false;

    psl->SetPath(targetExe.c_str());
    psl->SetWorkingDirectory(workDir.c_str());
    psl->SetDescription(desc.c_str());
    psl->SetIconLocation(targetExe.c_str(), 0);

    IPersistFile* ppf = nullptr;
    bool ok = false;
    if (SUCCEEDED(psl->QueryInterface(IID_PPV_ARGS(&ppf))) && ppf) {
        ok = SUCCEEDED(ppf->Save(lnkPath.c_str(), TRUE));
        ppf->Release();
    }
    psl->Release();
    return ok;
}

static void CloseRunningAppInstance() {
    HWND existing = FindWindowW(L"LiteSnapRec_Toolbar", nullptr);
    if (existing) {
        SendMessageTimeoutW(existing, WM_CLOSE, 0, 0, SMTO_ABORTIFHUNG, 2000, nullptr);
        Sleep(250);
    }
}

static bool ExtractPayloadExe(const std::wstring& destPath) {
    HRSRC hRes = FindResourceW(g_hInst, MAKEINTRESOURCEW(IDR_PAYLOAD_EXE), RT_RCDATA);
    if (!hRes) return false;
    HGLOBAL hData = LoadResource(g_hInst, hRes);
    if (!hData) return false;
    DWORD sz = SizeofResource(g_hInst, hRes);
    const void* pBytes = LockResource(hData);
    if (!pBytes || sz == 0) return false;

    HANDLE hFile = CreateFileW(destPath.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    DWORD written = 0;
    BOOL ok = WriteFile(hFile, pBytes, sz, &written, nullptr);
    CloseHandle(hFile);
    return (ok && written == sz);
}

static void WriteUninstallRegistry(const std::wstring& installDir, const std::wstring& mainExe,
                                   const std::wstring& uninstExe) {
    HKEY hKey = nullptr;
    const wchar_t* subKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\LiteSnapRec";
    if (RegCreateKeyExW(HKEY_CURRENT_USER, subKey, 0, nullptr, 0, KEY_WRITE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        auto setStr = [&](const wchar_t* name, const std::wstring& val) {
            RegSetValueExW(hKey, name, 0, REG_SZ,
                           reinterpret_cast<const BYTE*>(val.c_str()),
                           static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
        };
        auto setDword = [&](const wchar_t* name, DWORD val) {
            RegSetValueExW(hKey, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&val), sizeof(DWORD));
        };

        std::wstring uninstCmd = L"\"" + uninstExe + L"\" --uninstall";
        setStr(L"DisplayName", TR(L"轻录屏 LiteSnapRec", L"LiteSnapRec"));
        setStr(L"DisplayVersion", L"2.0.1");
        setStr(L"Publisher", L"oopvo (LiteSnapRec Open Source)");
        setStr(L"DisplayIcon", mainExe);
        setStr(L"InstallLocation", installDir);
        setStr(L"UninstallString", uninstCmd);
        setDword(L"EstimatedSize", 1150);
        setDword(L"NoModify", 1);
        setDword(L"NoRepair", 1);
        RegCloseKey(hKey);
    }
}

static bool PerformInstall(bool createDesktopLnk, bool launchAfter) {
    CloseRunningAppInstance();

    std::wstring localApp = GetKnownDir(FOLDERID_LocalAppData);
    if (localApp.empty()) return false;
    std::wstring progDir = localApp + L"\\Programs";
    CreateDirectoryW(progDir.c_str(), nullptr);
    g_installDir = progDir + L"\\LiteSnapRec";
    CreateDirectoryW(g_installDir.c_str(), nullptr);

    std::wstring mainExe   = g_installDir + L"\\LiteSnapRec.exe";
    std::wstring uninstExe = g_installDir + L"\\Uninstall.exe";

    if (!ExtractPayloadExe(mainExe)) return false;

    wchar_t selfPath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, selfPath, MAX_PATH);
    CopyFileW(selfPath, uninstExe.c_str(), FALSE);

    const wchar_t* lnkDesc = TR(L"轻录屏 LiteSnapRec - 极简超轻量区域录屏工具",
                                L"LiteSnapRec - Ultra-Lightweight Native Region Screen Recorder");

    // Start Menu shortcut
    std::wstring startPrograms = GetKnownDir(FOLDERID_Programs);
    if (!startPrograms.empty()) {
        std::wstring smName = g_isEnglish ? L"\\LiteSnapRec.lnk" : L"\\轻录屏 LiteSnapRec.lnk";
        CreateShellShortcut(mainExe, startPrograms + smName, g_installDir, lnkDesc);
    }

    // Desktop shortcut
    if (createDesktopLnk) {
        std::wstring desktop = GetKnownDir(FOLDERID_Desktop);
        if (!desktop.empty()) {
            std::wstring dtName = g_isEnglish ? L"\\LiteSnapRec.lnk" : L"\\轻录屏 LiteSnapRec.lnk";
            CreateShellShortcut(mainExe, desktop + dtName, g_installDir, lnkDesc);
        }
    }

    WriteUninstallRegistry(g_installDir, mainExe, uninstExe);

    if (launchAfter) {
        ShellExecuteW(nullptr, L"open", mainExe.c_str(), nullptr, g_installDir.c_str(), SW_SHOWNORMAL);
    }
    return true;
}

static void PerformUninstall() {
    CloseRunningAppInstance();

    std::wstring localApp = GetKnownDir(FOLDERID_LocalAppData);
    std::wstring instDir = localApp + L"\\Programs\\LiteSnapRec";
    DeleteFileW((instDir + L"\\LiteSnapRec.exe").c_str());
    DeleteFileW((instDir + L"\\轻录屏.exe").c_str());

    std::wstring startPrograms = GetKnownDir(FOLDERID_Programs);
    if (!startPrograms.empty()) {
        DeleteFileW((startPrograms + L"\\LiteSnapRec.lnk").c_str());
        DeleteFileW((startPrograms + L"\\轻录屏 LiteSnapRec.lnk").c_str());
        DeleteFileW((startPrograms + L"\\轻录屏.lnk").c_str());
    }
    std::wstring desktop = GetKnownDir(FOLDERID_Desktop);
    if (!desktop.empty()) {
        DeleteFileW((desktop + L"\\LiteSnapRec.lnk").c_str());
        DeleteFileW((desktop + L"\\轻录屏 LiteSnapRec.lnk").c_str());
        DeleteFileW((desktop + L"\\轻录屏.lnk").c_str());
    }

    RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\LiteSnapRec");

    // Schedule self-deletion of Uninstall.exe & folder
    wchar_t selfPath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, selfPath, MAX_PATH);
    std::wstring cmd = L"/c ping 127.0.0.1 -n 2 > nul & del /f /q \"" + std::wstring(selfPath) +
                       L"\" & rmdir /q \"" + instDir + L"\"";
    ShellExecuteW(nullptr, L"open", L"cmd.exe", cmd.c_str(), nullptr, SW_HIDE);
}

static void AddRoundPath(Gdiplus::GraphicsPath& path, Gdiplus::RectF r, float rad) {
    float d = rad * 2.0f;
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

static void GetLayoutRects(HWND hwnd, RECT& rcClose, RECT& rcChk1, RECT& rcChk2, RECT& rcBtn) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    UINT dpi = GetDpiCompat(hwnd);
    int cw = rc.right - rc.left;
    int ch = rc.bottom - rc.top;

    rcClose = {cw - Scale(40, dpi), Scale(10, dpi), cw - Scale(12, dpi), Scale(36, dpi)};
    rcChk1  = {Scale(36, dpi), Scale(128, dpi), cw - Scale(36, dpi), Scale(154, dpi)};
    rcChk2  = {Scale(36, dpi), Scale(158, dpi), cw - Scale(36, dpi), Scale(184, dpi)};
    rcBtn   = {Scale(36, dpi), ch - Scale(68, dpi), cw - Scale(36, dpi), ch - Scale(24, dpi)};
}

static LRESULT CALLBACK SetupWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        DWORD corner = DWMWCP_ROUND;
        DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
        return 0;
    }

    case WM_MOUSEMOVE: {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        RECT rcClose, rcChk1, rcChk2, rcBtn;
        GetLayoutRects(hwnd, rcClose, rcChk1, rcChk2, rcBtn);
        int hz = 0;
        if (PtInRect(&rcBtn, pt)) hz = 1;
        else if (PtInRect(&rcClose, pt)) hz = 2;
        else if (!g_isUninstaller && !g_installedDone && PtInRect(&rcChk1, pt)) hz = 3;
        else if (!g_isUninstaller && !g_installedDone && PtInRect(&rcChk2, pt)) hz = 4;
        if (hz != g_hoverZone) {
            g_hoverZone = hz;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }

    case WM_LBUTTONDOWN: {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        RECT rcClose, rcChk1, rcChk2, rcBtn;
        GetLayoutRects(hwnd, rcClose, rcChk1, rcChk2, rcBtn);

        if (PtInRect(&rcClose, pt)) {
            DestroyWindow(hwnd);
            return 0;
        }
        if (!g_isUninstaller && !g_installedDone) {
            if (PtInRect(&rcChk1, pt)) {
                g_optDesktopShortcut = !g_optDesktopShortcut;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (PtInRect(&rcChk2, pt)) {
                g_optLaunchNow = !g_optLaunchNow;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
        }
        if (PtInRect(&rcBtn, pt)) {
            if (g_installedDone) {
                DestroyWindow(hwnd);
            } else if (g_isUninstaller) {
                PerformUninstall();
                g_installedDone = true;
                g_statusMsg = TR(L"✓ 已成功卸载 轻录屏 LiteSnapRec", L"✓ LiteSnapRec has been uninstalled");
                InvalidateRect(hwnd, nullptr, FALSE);
            } else {
                if (PerformInstall(g_optDesktopShortcut, g_optLaunchNow)) {
                    g_installedDone = true;
                    g_statusMsg = TR(L"✓ 安装成功！随时按 F8 框选区域、F9 开始/结束录屏",
                                     L"✓ Installed! Press F8 to select region, F9 to record/stop");
                } else {
                    g_statusMsg = TR(L"安装失败，请先关闭正在运行的 轻录屏 后重试",
                                     L"Install failed. Please close running LiteSnapRec and retry");
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }

        ReleaseCapture();
        SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        int cw = rc.right - rc.left;
        int ch = rc.bottom - rc.top;

        HDC memDC = CreateCompatibleDC(hdc);
        HBITMAP memBmp = CreateCompatibleBitmap(hdc, cw, ch);
        HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

        Gdiplus::Graphics g(memDC);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

        Gdiplus::SolidBrush bg(Gdiplus::Color(255, 20, 23, 32));
        g.FillRectangle(&bg, 0, 0, cw, ch);
        Gdiplus::Pen border(Gdiplus::Color(255, 48, 56, 76), 1.0f);
        g.DrawRectangle(&border, 0, 0, cw - 1, ch - 1);

        UINT dpi = GetDpiCompat(hwnd);
        RECT rcClose, rcChk1, rcChk2, rcBtn;
        GetLayoutRects(hwnd, rcClose, rcChk1, rcChk2, rcBtn);

        if (g_hIcon) {
            int icoSz = Scale(44, dpi);
            DrawIconEx(memDC, Scale(36, dpi), Scale(32, dpi), g_hIcon, icoSz, icoSz, 0, nullptr, DI_NORMAL);
        }

        HFONT fTitle = CreateFontW(-Scale(18, dpi), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
        HFONT fSub   = CreateFontW(-Scale(12, dpi), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
        HFONT fBtn   = CreateFontW(-Scale(14, dpi), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");

        SetBkMode(memDC, TRANSPARENT);
        HGDIOBJ oldF = SelectObject(memDC, fTitle);
        SetTextColor(memDC, RGB(248, 250, 252));
        RECT rTitle = {Scale(92, dpi), Scale(30, dpi), cw - Scale(48, dpi), Scale(58, dpi)};
        DrawTextW(memDC,
                  g_isUninstaller ? TR(L"卸载 轻录屏 LiteSnapRec", L"Uninstall LiteSnapRec")
                                  : TR(L"轻录屏 LiteSnapRec v2.0.1", L"LiteSnapRec v2.0.1 Setup"),
                  -1, &rTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SelectObject(memDC, fSub);
        SetTextColor(memDC, g_installedDone ? RGB(52, 211, 153) : RGB(148, 163, 184));
        RECT rSub = {Scale(92, dpi), Scale(58, dpi), cw - Scale(24, dpi), Scale(84, dpi)};
        DrawTextW(memDC, g_statusMsg.c_str(), -1, &rSub, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        // Close button
        if (g_hoverZone == 2) {
            Gdiplus::GraphicsPath cp;
            AddRoundPath(cp, Gdiplus::RectF((float)rcClose.left, (float)rcClose.top,
                                            (float)(rcClose.right - rcClose.left),
                                            (float)(rcClose.bottom - rcClose.top)), (float)Scale(6, dpi));
            Gdiplus::SolidBrush cbr(Gdiplus::Color(255, 220, 45, 55));
            g.FillPath(&cbr, &cp);
        }
        SetTextColor(memDC, RGB(203, 213, 225));
        DrawTextW(memDC, L"×", -1, &rcClose, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // Checkboxes
        if (!g_isUninstaller && !g_installedDone) {
            auto drawChk = [&](const RECT& r, bool checked, const wchar_t* text) {
                int boxSz = Scale(16, dpi);
                int by = r.top + ((r.bottom - r.top) - boxSz) / 2;
                Gdiplus::RectF bf((float)r.left, (float)by, (float)boxSz, (float)boxSz);
                Gdiplus::GraphicsPath bp;
                AddRoundPath(bp, bf, (float)Scale(4, dpi));
                Gdiplus::SolidBrush bbr(checked ? Gdiplus::Color(255, 239, 68, 68) : Gdiplus::Color(255, 34, 39, 54));
                Gdiplus::Pen bpen(checked ? Gdiplus::Color(255, 248, 113, 113) : Gdiplus::Color(255, 71, 85, 105), 1.0f);
                g.FillPath(&bbr, &bp);
                g.DrawPath(&bpen, &bp);

                if (checked) {
                    Gdiplus::Pen tickPen(Gdiplus::Color(255, 255, 255, 255), 2.0f);
                    g.DrawLine(&tickPen, bf.X + boxSz * 0.22f, bf.Y + boxSz * 0.52f,
                               bf.X + boxSz * 0.44f, bf.Y + boxSz * 0.74f);
                    g.DrawLine(&tickPen, bf.X + boxSz * 0.44f, bf.Y + boxSz * 0.74f,
                               bf.X + boxSz * 0.78f, bf.Y + boxSz * 0.28f);
                }

                RECT tr = {r.left + boxSz + Scale(10, dpi), r.top, r.right, r.bottom};
                SetTextColor(memDC, RGB(226, 232, 240));
                DrawTextW(memDC, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            };

            drawChk(rcChk1, g_optDesktopShortcut,
                    TR(L"在桌面和开始菜单创建快捷方式", L"Create Desktop and Start Menu shortcuts"));
            drawChk(rcChk2, g_optLaunchNow,
                    TR(L"安装完成后立即启动 轻录屏", L"Launch LiteSnapRec immediately"));
        } else if (g_installedDone && !g_isUninstaller) {
            RECT rPath = {Scale(36, dpi), Scale(132, dpi), cw - Scale(36, dpi), Scale(176, dpi)};
            SetTextColor(memDC, RGB(148, 163, 184));
            std::wstring info = std::wstring(TR(L"安装位置: ", L"Location: ")) + g_installDir;
            DrawTextW(memDC, info.c_str(), -1, &rPath, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
        }

        // Primary CTA button
        Gdiplus::GraphicsPath btnPath;
        AddRoundPath(btnPath, Gdiplus::RectF((float)rcBtn.left, (float)rcBtn.top,
                                             (float)(rcBtn.right - rcBtn.left),
                                             (float)(rcBtn.bottom - rcBtn.top)), (float)Scale(10, dpi));
        Gdiplus::Color btnCol = g_installedDone
            ? (g_hoverZone == 1 ? Gdiplus::Color(255, 22, 195, 138) : Gdiplus::Color(255, 16, 175, 122))
            : (g_hoverZone == 1 ? Gdiplus::Color(255, 239, 68, 68) : Gdiplus::Color(255, 218, 48, 58));
        Gdiplus::SolidBrush btnBr(btnCol);
        g.FillPath(&btnBr, &btnPath);

        SelectObject(memDC, fBtn);
        SetTextColor(memDC, RGB(255, 255, 255));
        const wchar_t* btnText = g_installedDone ? TR(L"完成", L"Finish")
                               : g_isUninstaller ? TR(L"确认卸载", L"Uninstall")
                                                 : TR(L"一键快速安装", L"One-Click Install");
        DrawTextW(memDC, btnText, -1, &rcBtn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SelectObject(memDC, oldF);
        DeleteObject(fTitle);
        DeleteObject(fSub);
        DeleteObject(fBtn);

        BitBlt(hdc, 0, 0, cw, ch, memDC, 0, 0, SRCCOPY);
        SelectObject(memDC, oldBmp);
        DeleteObject(memBmp);
        DeleteDC(memDC);

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR lpCmdLine, int) {
    g_hInst = hInstance;
    HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    g_isEnglish = (PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_CHINESE);
    if (lpCmdLine && std::wcsstr(lpCmdLine, L"--lang=en") != nullptr) g_isEnglish = true;
    if (lpCmdLine && std::wcsstr(lpCmdLine, L"--lang=zh") != nullptr) g_isEnglish = false;

    g_statusMsg = TR(L"极简 · 超低内存 · 区域框选 · 系统内录 · 微信一键粘贴",
                     L"~0.68 MB RAM · Window Snap · System Audio · Instant Clipboard");

    wchar_t selfName[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, selfName, MAX_PATH);
    if ((lpCmdLine && std::wcsstr(lpCmdLine, L"--uninstall") != nullptr) ||
        std::wcsstr(selfName, L"Uninstall") != nullptr) {
        g_isUninstaller = true;
        g_statusMsg = TR(L"将移除程序文件、桌面与开始菜单快捷方式",
                         L"Removes application files and shortcuts cleanly");
    }

    if (lpCmdLine && std::wcsstr(lpCmdLine, L"--silent") != nullptr) {
        bool ok = g_isUninstaller ? (PerformUninstall(), true) : PerformInstall(true, false);
        if (SUCCEEDED(hrCo)) CoUninitialize();
        return ok ? 0 : 1;
    }

    Gdiplus::GdiplusStartupInput gdiIn;
    Gdiplus::GdiplusStartup(&g_gdiToken, &gdiIn, nullptr);

    g_hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(1));

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = SetupWndProc;
    wc.hInstance = hInstance;
    wc.hIcon = g_hIcon;
    wc.hIconSm = g_hIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"LiteSnapRec_SetupWnd";
    RegisterClassExW(&wc);

    UINT dpi = GetDpiCompat(nullptr);
    int w = Scale(460, dpi);
    int h = Scale(275, dpi);
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, L"LiteSnapRec_SetupWnd",
                                TR(L"轻录屏 LiteSnapRec 安装程序", L"LiteSnapRec Setup"),
                                WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX,
                                x, y, w, h, nullptr, nullptr, hInstance, nullptr);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    Gdiplus::GdiplusShutdown(g_gdiToken);
    if (SUCCEEDED(hrCo)) CoUninitialize();
    return 0;
}
