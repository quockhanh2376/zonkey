
#include <windows.h>
#include <shellapi.h>
#include <winreg.h>
#include "CayData.h"
#include "CayEngine.h"
#include "KeyboardHookManager.h"
#include "InputInjector.h"
#include "resource.h"
#include "ConfigManager.h"
#include "TechDictionary.h"
#include "Shortcut.h"
#include "SpellFix.h"
#include "build_info.h"
#include <algorithm>
#include <commdlg.h>

#pragma comment(linker, "/NODEFAULTLIB")
#pragma comment(linker, "/OPT:REF")
#pragma comment(linker, "/OPT:ICF")
#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")

#define WM_TRAYICON (WM_USER + 1)

#define IDM_TOGGLE 1001
#define IDM_AUTOSTART 1002
#define IDM_ABOUT 1003
#define IDM_EXIT 1004
#define IDM_SETTINGS 1005
#define IDM_RESTART_ADMIN 1006
#define IDM_OPEN_DICT 1007

HWND g_hWnd = nullptr;
HWND g_hDlg = nullptr;
HINSTANCE g_hInstance = nullptr;
HANDLE g_hMutex = nullptr;
NOTIFYICONDATAW g_nid = { 0 };
Cay::TelexEngine g_engine;
CayIME::InputHookManager* g_hookManager = nullptr;

bool g_enabled = true;
HICON g_iconOn = nullptr;
HICON g_iconOff = nullptr;

ConfigData g_config;
bool g_capturingHotkey = false;
HWINEVENTHOOK g_winEventHook = nullptr;
HWND g_hExcludeDlg = nullptr;

// Forward declarations
void Toggle();
void UpdateTrayIcon(bool isAdd = false);
bool IsElevated();
bool IsAutoStart();
void SetAutoStart(bool on);
bool RestartAsAdmin(HWND hWnd);

// Macro lookup callback
const wchar_t* MacroLookupCallback(const wchar_t* input) {
    if (!input) return nullptr;
    auto it = g_config.macros.find(input);
    if (it != g_config.macros.end()) {
        return it->second.c_str();
    }
    return nullptr;
}

// Refresh Macro ListBox
// `hintWhenEmpty`: danh sách trống thì hiện một dòng hướng dẫn (chỉ dùng ở cửa sổ Cấu hình).
void RefreshMacroList(HWND hDlg, bool hintWhenEmpty = false) {
    HWND hList = GetDlgItem(hDlg, IDC_LST_MACROS);
    SendMessage(hList, LB_RESETCONTENT, 0, 0);
    for (const auto& pair : g_config.macros) {
        std::wstring item = pair.first + L" \x2192 " + pair.second; // Mũi tên ->
        SendMessageW(hList, LB_ADDSTRING, 0, (LPARAM)item.c_str());
    }
    if (hintWhenEmpty && g_config.macros.empty())
        SendMessageW(hList, LB_ADDSTRING, 0, (LPARAM)L"(Chưa có từ gõ tắt. Nhấp đúp vào đây để thêm.)");
}

// Ứng dụng tự nhớ (tắt bằng phím tắt) được hiện kèm hậu tố này để phân biệt với ứng dụng ngoại trừ.
static const wchar_t kRememberedSuffix[] = L"  (tự nhớ)";
// Tiêu đề cửa sổ ngoại trừ được hiện với tiền tố này.
static const wchar_t kTitlePrefix[] = L"Tiêu đề chứa: ";

// Refresh Disabled Apps ListBox
void RefreshDisabledAppList(HWND hDlg) {
    HWND hList = GetDlgItem(hDlg, IDC_LST_DISABLED_APPS);
    SendMessage(hList, LB_RESETCONTENT, 0, 0);
    for (const auto& app : g_config.excludedApps) {
        SendMessageW(hList, LB_ADDSTRING, 0, (LPARAM)app.c_str());
    }
    for (const auto& t : g_config.excludedTitles) {
        SendMessageW(hList, LB_ADDSTRING, 0, (LPARAM)(kTitlePrefix + t).c_str());
    }
    for (const auto& app : g_config.disabledApps) {
        SendMessageW(hList, LB_ADDSTRING, 0, (LPARAM)(app + kRememberedSuffix).c_str());
    }
}

// Format Hotkey String
std::wstring GetHotkeyString() {
    std::wstring s;
    if (g_config.ctrl) s += L"Ctrl + ";
    if (g_config.shift) s += L"Shift + ";
    if (g_config.alt) s += L"Alt + ";
    if (g_config.win) s += L"Win + ";
    if (g_config.vkCode != 0 && g_config.vkCode != VK_CONTROL && g_config.vkCode != VK_LCONTROL && g_config.vkCode != VK_RCONTROL &&
        g_config.vkCode != VK_SHIFT && g_config.vkCode != VK_LSHIFT && g_config.vkCode != VK_RSHIFT &&
        g_config.vkCode != VK_MENU && g_config.vkCode != VK_LMENU && g_config.vkCode != VK_RMENU &&
        g_config.vkCode != VK_LWIN && g_config.vkCode != VK_RWIN) {
        wchar_t name[64];
        if (GetKeyNameTextW(MapVirtualKeyW(g_config.vkCode, MAPVK_VK_TO_VSC) << 16, name, 64) > 0) {
            s += name;
        } else {
            s += L"Key(" + std::to_wstring(g_config.vkCode) + L")";
        }
    } else {
        if (!s.empty()) s.pop_back(), s.pop_back(), s.pop_back();
    }
    if (s.empty()) return L"None";
    return s;
}

INT_PTR CALLBACK MacroDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_INITDIALOG:
        RefreshMacroList(hDlg);
        return (INT_PTR)TRUE;
    case WM_COMMAND:
        if (HIWORD(wParam) == EN_SETFOCUS) {
            if (LOWORD(wParam) == IDC_TXT_MACRO_KEY || LOWORD(wParam) == IDC_TXT_MACRO_VAL) {
                SendMessage(hDlg, DM_SETDEFID, IDC_BTN_MACRO_ADD, 0);
                PostMessage((HWND)lParam, EM_SETSEL, 0, -1);
            }
        }
        else if (HIWORD(wParam) == EN_KILLFOCUS) {
            if (LOWORD(wParam) == IDC_TXT_MACRO_KEY || LOWORD(wParam) == IDC_TXT_MACRO_VAL) {
                SendMessage(hDlg, DM_SETDEFID, IDOK, 0);
            }
        }
        
        if (LOWORD(wParam) == IDC_BTN_MACRO_ADD) {
            wchar_t key[64], val[128];
            GetDlgItemTextW(hDlg, IDC_TXT_MACRO_KEY, key, 64);
            GetDlgItemTextW(hDlg, IDC_TXT_MACRO_VAL, val, 128);
            if (wcslen(key) > 0 && wcslen(val) > 0) {
                g_config.macros[key] = val;
                ConfigManager::SaveConfig(g_config);
                RefreshMacroList(hDlg);
                SetDlgItemTextW(hDlg, IDC_TXT_MACRO_KEY, L"");
                SetDlgItemTextW(hDlg, IDC_TXT_MACRO_VAL, L"");
                SetFocus(GetDlgItem(hDlg, IDC_TXT_MACRO_KEY));
            }
        }
        else if (LOWORD(wParam) == IDC_LST_MACROS && HIWORD(wParam) == LBN_DBLCLK) {
            HWND hList = GetDlgItem(hDlg, IDC_LST_MACROS);
            int idx = (int)SendMessage(hList, LB_GETCURSEL, 0, 0);
            if (idx != LB_ERR) {
                int len = (int)SendMessage(hList, LB_GETTEXTLEN, idx, 0);
                std::wstring item(len, L'\0');
                SendMessageW(hList, LB_GETTEXT, idx, (LPARAM)&item[0]);
                size_t pos = item.find(L" \x2192 ");
                if (pos != std::wstring::npos) {
                    std::wstring key = item.substr(0, pos);
                    std::wstring val = item.substr(pos + 3);
                    
                    g_config.macros.erase(key);
                    ConfigManager::SaveConfig(g_config);
                    RefreshMacroList(hDlg);
                    
                    SetDlgItemTextW(hDlg, IDC_TXT_MACRO_KEY, key.c_str());
                    SetDlgItemTextW(hDlg, IDC_TXT_MACRO_VAL, val.c_str());
                    SetFocus(GetDlgItem(hDlg, IDC_TXT_MACRO_VAL));
                }
            }
        }
        else if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL) {
            EndDialog(hDlg, 0);
            return (INT_PTR)TRUE;
        }
        break;
    }
    return (INT_PTR)FALSE;
}

INT_PTR CALLBACK ExcludeDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_INITDIALOG:
        g_hExcludeDlg = hDlg;
        RefreshDisabledAppList(hDlg);
        SendDlgItemMessageW(hDlg, IDC_CHK_AUTO_REMEMBER, BM_SETCHECK, g_config.autoRememberApp ? BST_CHECKED : BST_UNCHECKED, 0);
        return (INT_PTR)TRUE;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_CHK_AUTO_REMEMBER) {
            g_config.autoRememberApp = (SendDlgItemMessageW(hDlg, IDC_CHK_AUTO_REMEMBER, BM_GETCHECK, 0, 0) == BST_CHECKED);
            ConfigManager::SaveConfig(g_config);
        }
        else if (LOWORD(wParam) == IDC_LST_DISABLED_APPS && HIWORD(wParam) == LBN_DBLCLK) {
            HWND hList = GetDlgItem(hDlg, IDC_LST_DISABLED_APPS);
            int idx = (int)SendMessage(hList, LB_GETCURSEL, 0, 0);
            if (idx != LB_ERR) {
                int len = (int)SendMessage(hList, LB_GETTEXTLEN, idx, 0);
                std::wstring item(len, L'\0');
                SendMessageW(hList, LB_GETTEXT, idx, (LPARAM)&item[0]);

                // Mục có hậu tố "(tự nhớ)" thuộc danh sách tự nhớ, còn lại là ứng dụng ngoại trừ.
                std::wstring suffix(kRememberedSuffix);
                bool remembered = item.size() > suffix.size() &&
                                  item.compare(item.size() - suffix.size(), suffix.size(), suffix) == 0;
                if (remembered) item.resize(item.size() - suffix.size());
                std::wstring prefix(kTitlePrefix);
                bool isTitle = !remembered && item.compare(0, prefix.size(), prefix) == 0;
                if (isTitle) item.erase(0, prefix.size());
                auto& list = remembered ? g_config.disabledApps
                           : isTitle    ? g_config.excludedTitles
                                        : g_config.excludedApps;

                auto it = std::find(list.begin(), list.end(), item);
                if (it != list.end()) {
                    list.erase(it);
                    ConfigManager::SaveConfig(g_config);
                    RefreshDisabledAppList(hDlg);
                }
            }
        }
        else if (LOWORD(wParam) == IDC_BTN_ADD_APP) {
            wchar_t filename[MAX_PATH] = {0};
            OPENFILENAMEW ofn = {0};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = hDlg;
            ofn.lpstrFilter = L"Executable Files (*.exe)\0*.exe\0All Files (*.*)\0*.*\0";
            ofn.lpstrFile = filename;
            ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
            if (GetOpenFileNameW(&ofn)) {
                std::wstring fullPath(filename);
                size_t pos = fullPath.find_last_of(L"\\/");
                std::wstring exeName = (pos != std::wstring::npos) ? fullPath.substr(pos + 1) : fullPath;
                if (!ConfigManager::InList(g_config.excludedApps, exeName)) {
                    g_config.excludedApps.push_back(exeName);
                    // Đã ngoại trừ thì không cần nằm trong danh sách tự nhớ nữa.
                    for (auto it = g_config.disabledApps.begin(); it != g_config.disabledApps.end(); ) {
                        if (ConfigManager::InList({ *it }, exeName)) it = g_config.disabledApps.erase(it); else ++it;
                    }
                    ConfigManager::SaveConfig(g_config);
                    RefreshDisabledAppList(hDlg);
                }
            }
        }
        else if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL) {
            g_hExcludeDlg = nullptr;
            EndDialog(hDlg, 0);
            return (INT_PTR)TRUE;
        }
        break;
    case WM_DESTROY:
        g_hExcludeDlg = nullptr;
        break;
    }
    return (INT_PTR)FALSE;
}

INT_PTR CALLBACK SettingsDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_INITDIALOG:
        SetDlgItemTextW(hDlg, IDC_TXT_HOTKEY, GetHotkeyString().c_str());
        SetDlgItemTextW(hDlg, IDC_LBL_VERSION, L"Phiên bản " _CRT_WIDE(ZONKEY_VERSION_STR) L" (" _CRT_WIDE(ZONKEY_COMMIT) L")");
        SendDlgItemMessageW(hDlg, IDC_CHK_EXTRA_INITIALS, BM_SETCHECK, g_config.extraInitials ? BST_CHECKED : BST_UNCHECKED, 0);
        SendDlgItemMessageW(hDlg, IDC_CHK_SPELL_FIX, BM_SETCHECK, g_config.spellFix ? BST_CHECKED : BST_UNCHECKED, 0);
        SendDlgItemMessageW(hDlg, IDC_CHK_RUN_AS_ADMIN, BM_SETCHECK, g_config.runAsAdmin ? BST_CHECKED : BST_UNCHECKED, 0);
        RefreshMacroList(hDlg, true);
        return (INT_PTR)TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_BTN_HOTKEY_SAVE) {
            g_capturingHotkey = true;
            SetDlgItemTextW(hDlg, IDC_TXT_HOTKEY, L"[Nhấn phím tắt mới...]");
            SetFocus(GetDlgItem(hDlg, IDC_STATIC)); // Unfocus to avoid editing
        }
        else if (LOWORD(wParam) == IDC_BTN_OPEN_MACRO ||
                 (LOWORD(wParam) == IDC_LST_MACROS && HIWORD(wParam) == LBN_DBLCLK)) {
            DialogBoxParamW(g_hInstance, MAKEINTRESOURCEW(IDD_MACRO_DIALOG), hDlg, MacroDlgProc, 0);
            RefreshMacroList(hDlg, true);
        }
        else if (LOWORD(wParam) == IDC_BTN_OPEN_EXCLUDE) {
            DialogBoxParamW(g_hInstance, MAKEINTRESOURCEW(IDD_EXCLUDE_DIALOG), hDlg, ExcludeDlgProc, 0);
        }
        else if (LOWORD(wParam) == IDC_CHK_SPELL_FIX || LOWORD(wParam) == IDC_CHK_EXTRA_INITIALS || LOWORD(wParam) == IDC_CHK_RUN_AS_ADMIN) {
            SetDlgItemTextW(hDlg, IDC_BTN_SAVE, L"Lưu"); // có thay đổi chưa lưu
        }
        else if (LOWORD(wParam) == IDC_BTN_SAVE) {
            // Hai ô tích chỉ có hiệu lực và được ghi vào zonkey.dat khi bấm Lưu.
            g_config.spellFix = (SendDlgItemMessageW(hDlg, IDC_CHK_SPELL_FIX, BM_GETCHECK, 0, 0) == BST_CHECKED);
            g_config.extraInitials = (SendDlgItemMessageW(hDlg, IDC_CHK_EXTRA_INITIALS, BM_GETCHECK, 0, 0) == BST_CHECKED);
            ConfigManager::SaveConfig(g_config);
            g_engine.OnSpellFix = g_config.spellFix ? SpellFix::Lookup : nullptr;
            g_engine.allowExtraInitials = g_config.extraInitials;
            g_engine.ResetFull();
            SetDlgItemTextW(hDlg, IDC_BTN_SAVE, L"Đã lưu");

            bool runAsAdmin = (SendDlgItemMessageW(hDlg, IDC_CHK_RUN_AS_ADMIN, BM_GETCHECK, 0, 0) == BST_CHECKED);
            if (runAsAdmin != g_config.runAsAdmin) {
                g_config.runAsAdmin = runAsAdmin;
                ConfigManager::SaveConfig(g_config);
                if (runAsAdmin && !IsElevated()) {
                    // Bản quyền admin mới mở sẽ tự chuyển tự khởi động sang Task Scheduler (SyncAutoStartPath).
                    if (RestartAsAdmin(hDlg)) {
                        DestroyWindow(hDlg);
                        g_hDlg = nullptr;
                        Shell_NotifyIconW(NIM_DELETE, &g_nid);
                        PostQuitMessage(0);
                        return (INT_PTR)TRUE;
                    }
                    // Bấm No ở UAC: bỏ tuỳ chọn để lần sau không hỏi lại khi khởi động.
                    g_config.runAsAdmin = false;
                    ConfigManager::SaveConfig(g_config);
                    SendDlgItemMessageW(hDlg, IDC_CHK_RUN_AS_ADMIN, BM_SETCHECK, BST_UNCHECKED, 0);
                } else if (IsAutoStart()) {
                    SetAutoStart(true); // đổi giữa khoá Run và tác vụ admin
                }
            }
        }
        else if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL) {
            DestroyWindow(hDlg);
            g_hDlg = nullptr;
            g_capturingHotkey = false;
            return (INT_PTR)TRUE;
        }
        break;

    case WM_CTLCOLORSTATIC:
        // Dòng tác giả màu tím, nền theo cửa sổ.
        if (GetDlgCtrlID((HWND)lParam) == IDC_LBL_AUTHOR) {
            SetTextColor((HDC)wParam, RGB(128, 0, 255));
            SetBkMode((HDC)wParam, TRANSPARENT);
            return (INT_PTR)GetSysColorBrush(COLOR_BTNFACE);
        }
        break;
    }
    return (INT_PTR)FALSE;
}

void ShowSettings() {
    if (!g_hDlg) {
        g_hDlg = CreateDialogParamW(g_hInstance, MAKEINTRESOURCEW(IDD_SETTINGS_DIALOG), nullptr, SettingsDlgProc, 0);
        ShowWindow(g_hDlg, SW_SHOW);
    } else {
        SetForegroundWindow(g_hDlg);
    }
}

// Biểu tượng khay: một chữ cái trên nền tối (nền tối để chữ trắng vẫn đọc được
// trên thanh tác vụ sáng). V xanh lá = đang gõ tiếng Việt, E trắng = tiếng Anh.
HICON CreateTrayIcon(const wchar_t* letter, COLORREF textColor) {
    int width = GetSystemMetrics(SM_CXSMICON);
    int height = GetSystemMetrics(SM_CYSMICON);
    
    HDC hdc = GetDC(nullptr);
    HDC hMemDC = CreateCompatibleDC(hdc);
    HBITMAP hBitmap = CreateCompatibleBitmap(hdc, width, height);
    
    HBITMAP hOldBitmap = (HBITMAP)SelectObject(hMemDC, hBitmap);
    
    RECT rect = { 0, 0, width, height };
    HBRUSH hBrush = CreateSolidBrush(RGB(32, 32, 32));
    FillRect(hMemDC, &rect, hBrush);
    DeleteObject(hBrush);

    SetTextColor(hMemDC, textColor);
    SetBkMode(hMemDC, TRANSPARENT);
    // Chữ cao hơn ô 52% (phần thừa là khoảng trống trên/dưới của font; ở icon 16 px chữ chạm sát mép trên)
    HFONT hFont = CreateFontW(MulDiv(height, 152, 100), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, L"Arial");
    HFONT hOldFont = (HFONT)SelectObject(hMemDC, hFont);
    DrawTextW(hMemDC, letter, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    
    SelectObject(hMemDC, hOldFont);
    DeleteObject(hFont);
    SelectObject(hMemDC, hOldBitmap);
    DeleteDC(hMemDC);
    ReleaseDC(nullptr, hdc);
    
    // Tạo mask monochrome (tất cả 0s / đen nghĩa là bitmap màu opaque)
    BYTE maskBits[1024] = {0}; // đủ cho icon tới 64x64 ở màn hình DPI cao
    HBITMAP hMask = CreateBitmap(width, height, 1, 1, maskBits);
    
    ICONINFO ii = { 0 };
    ii.fIcon = TRUE;
    ii.hbmMask = hMask;
    ii.hbmColor = hBitmap;
    
    HICON hIcon = CreateIconIndirect(&ii);
    
    DeleteObject(hMask);
    DeleteObject(hBitmap);
    
    return hIcon;
}

bool IsElevated() {
    HANDLE token = nullptr;
    TOKEN_ELEVATION elevation = { 0 };
    DWORD size = 0;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size);
    CloseHandle(token);
    return elevation.TokenIsElevated != 0;
}

// Chạy schtasks.exe ẩn, trả về mã thoát (0 = thành công).
DWORD RunSchtasks(std::wstring args) {
    std::wstring cmd = L"schtasks.exe " + args;
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return (DWORD)-1;
    WaitForSingleObject(pi.hProcess, 15000);
    DWORD code = (DWORD)-1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code;
}

// Tác vụ "Zonkey" trong Task Scheduler: cách duy nhất để tự khởi động với quyền admin mà không hỏi UAC.
bool HasAdminTask() { return RunSchtasks(L"/Query /TN Zonkey") == 0; }

// Tạo (hoặc ghi đè) tác vụ chạy Zonkey quyền cao nhất khi người dùng này đăng nhập. Cần đang chạy quyền admin.
// Dùng XML vì mặc định của schtasks /Create dừng tác vụ sau 72 giờ và không chạy khi dùng pin.
bool CreateAdminTask() {
    wchar_t exePath[MAX_PATH], domain[128] = { 0 }, user[128] = { 0 }, tempDir[MAX_PATH], xmlPath[MAX_PATH];
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    GetEnvironmentVariableW(L"USERDOMAIN", domain, 128);
    GetEnvironmentVariableW(L"USERNAME", user, 128);
    std::wstring account = std::wstring(domain) + L"\\" + user;
    std::wstring exe;
    for (const wchar_t* p = exePath; *p; ++p) {
        if (*p == L'&') exe += L"&amp;"; else if (*p == L'<') exe += L"&lt;"; else if (*p == L'>') exe += L"&gt;"; else exe += *p;
    }
    std::wstring xml =
        L"\xFEFF<?xml version=\"1.0\" encoding=\"UTF-16\"?>\r\n"
        L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\r\n"
        L"  <Triggers><LogonTrigger><Enabled>true</Enabled><UserId>" + account + L"</UserId></LogonTrigger></Triggers>\r\n"
        L"  <Principals><Principal id=\"Author\"><UserId>" + account + L"</UserId><LogonType>InteractiveToken</LogonType>"
        L"<RunLevel>HighestAvailable</RunLevel></Principal></Principals>\r\n"
        L"  <Settings><MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>"
        L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
        L"<ExecutionTimeLimit>PT0S</ExecutionTimeLimit><Priority>4</Priority></Settings>\r\n"
        L"  <Actions Context=\"Author\"><Exec><Command>" + exe + L"</Command></Exec></Actions>\r\n"
        L"</Task>\r\n";
    GetTempPathW(MAX_PATH, tempDir);
    lstrcpyW(xmlPath, tempDir);
    lstrcatW(xmlPath, L"zonkey-task.xml");
    HANDLE f = CreateFileW(xmlPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    WriteFile(f, xml.c_str(), (DWORD)(xml.size() * sizeof(wchar_t)), &written, nullptr);
    CloseHandle(f);
    bool ok = RunSchtasks(L"/Create /TN Zonkey /XML \"" + std::wstring(xmlPath) + L"\" /F") == 0;
    DeleteFileW(xmlPath);
    return ok;
}

bool HasRunKey() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD type;
        if (RegQueryValueExW(hKey, L"Zonkey", nullptr, &type, nullptr, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(hKey);
            return true;
        }
        RegCloseKey(hKey);
    }
    return false;
}

bool IsAutoStart() { return HasRunKey() || HasAdminTask(); }

// Bật/tắt tự khởi động. "Luôn chạy quyền admin" (và đang có quyền admin): dùng tác vụ Task Scheduler;
// còn lại: khoá Run như cũ. Chỉ để lại một trong hai, tránh mở Zonkey hai lần khi đăng nhập.
void SetAutoStart(bool on) {
    bool viaTask = on && g_config.runAsAdmin && IsElevated() && CreateAdminTask();
    bool taskLeft = false;
    if (!viaTask && HasAdminTask()) taskLeft = RunSchtasks(L"/Delete /TN Zonkey /F") != 0; // xoá cần quyền admin
    bool useRunKey = on && !viaTask && !taskLeft;
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_WRITE, &hKey) == ERROR_SUCCESS) {
        if (useRunKey) {
            wchar_t exePath[MAX_PATH];
            GetModuleFileNameW(nullptr, exePath, MAX_PATH);
            RegSetValueExW(hKey, L"Zonkey", 0, REG_SZ, (const BYTE*)exePath, (DWORD)(lstrlenW(exePath) + 1) * sizeof(wchar_t));
        } else {
            RegDeleteValueW(hKey, L"Zonkey");
        }
        RegCloseKey(hKey);
    }
}

void ToggleAutoStart() { SetAutoStart(!IsAutoStart()); }

// Tự khởi động trỏ đúng file đang chạy và đúng cách (khoá Run hay tác vụ admin). Registry lưu đường dẫn lúc bật
// tính năng; chép bản mới sang thư mục khác (hay từng bật khi chạy bản build thử) thì Windows vẫn mở bản cũ.
void SyncAutoStartPath() {
    if (IsAutoStart()) SetAutoStart(true);
}

// Mở lại Zonkey quyền admin (hiện hộp thoại UAC). Thành công: tiến trình này phải thoát ngay.
bool RestartAsAdmin(HWND hWnd) {
    if (g_hMutex) {
        ReleaseMutex(g_hMutex);
        CloseHandle(g_hMutex);
        g_hMutex = nullptr;
    }
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    SHELLEXECUTEINFOW sei = { sizeof(sei) };
    sei.hwnd = hWnd;
    sei.lpVerb = L"runas";
    sei.lpFile = exePath;
    sei.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&sei)) return true;
    // Người dùng bấm No ở UAC: giữ lại khoá chạy một bản.
    wchar_t mutexName[256];
    wchar_t userName[256];
    DWORD userNameLen = 256;
    GetUserNameW(userName, &userNameLen);
    wsprintfW(mutexName, L"Global\\Zonkey_%s", userName);
    g_hMutex = CreateMutexW(nullptr, TRUE, mutexName);
    return false;
}

void UpdateTrayIcon(bool isAdd) {
    g_nid.hIcon = g_enabled ? g_iconOn : g_iconOff;
    std::wstring hotkeyStr = GetHotkeyString();
    std::wstring tip = g_enabled ? L"Zonkey - Bật (" + hotkeyStr + L" để tắt)" : L"Zonkey - Tắt (" + hotkeyStr + L" để bật)";
    
    // limit length to 127 chars
    wcsncpy_s(g_nid.szTip, tip.c_str(), 127);
    
    Shell_NotifyIconW(isAdd ? NIM_ADD : NIM_MODIFY, &g_nid);
}

std::wstring GetProcessName(HWND hwnd) {
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0) return L"";
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProcess) return L"";
    wchar_t path[MAX_PATH];
    DWORD size = MAX_PATH;
    std::wstring result;
    if (QueryFullProcessImageNameW(hProcess, 0, path, &size)) {
        std::wstring fullPath(path);
        size_t pos = fullPath.find_last_of(L"\\/");
        if (pos != std::wstring::npos) {
            result = fullPath.substr(pos + 1);
        } else {
            result = fullPath;
        }
    }
    CloseHandle(hProcess);
    return result;
}

void Toggle() {
    g_enabled = !g_enabled;
    UpdateTrayIcon();
    g_engine.ResetFull();
    MessageBeep(MB_OK);

    // Không tự nhớ cửa sổ của chính Zonkey (menu khay, cửa sổ cấu hình), ứng dụng ngoại trừ hay trình duyệt.
    HWND fg = GetForegroundWindow();
    DWORD fgPid = 0;
    GetWindowThreadProcessId(fg, &fgPid);
    if (g_config.autoRememberApp && fgPid != GetCurrentProcessId()) {
        std::wstring exeName = GetProcessName(fg);
        if (!exeName.empty() && !ConfigManager::IsAppExcluded(g_config, exeName) && !ConfigManager::IsNeverRemembered(exeName)) {
            bool found = false;
            for (auto it = g_config.disabledApps.begin(); it != g_config.disabledApps.end(); ++it) {
                if (ConfigManager::InList({ *it }, exeName)) {
                    if (g_enabled) {
                        g_config.disabledApps.erase(it);
                    }
                    found = true;
                    break;
                }
            }
            if (!g_enabled && !found) {
                g_config.disabledApps.push_back(exeName);
            }
            ConfigManager::SaveConfig(g_config);
            if (g_hExcludeDlg) {
                RefreshDisabledAppList(g_hExcludeDlg);
            }
        }
    }
}

void ShowContextMenu(POINT pt) {
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING, IDM_SETTINGS, L"Cấu hình Zonkey");
    AppendMenuW(hMenu, MF_STRING, IDM_OPEN_DICT, L"Mở từ điển");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_RESTART_ADMIN, L"Mở lại quyền admin");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING | (IsAutoStart() ? MF_CHECKED : MF_UNCHECKED), IDM_AUTOSTART, L"Tự khởi động");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_EXIT, L"Thoát");

    SetForegroundWindow(g_hWnd);
    TrackPopupMenu(hMenu, TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, g_hWnd, nullptr);
    DestroyMenu(hMenu);
}

// Cửa sổ đang được chọn có thuộc ứng dụng ngoại trừ không. Kiểm tra ở mỗi phím, nhớ
// kết quả theo cửa sổ để không phải tra tên tiến trình mỗi lần.
// Tiêu đề cửa sổ; InternalGetWindowText không gửi message sang tiến trình khác nên không bị treo.
std::wstring GetWindowTitle(HWND hwnd) {
    wchar_t title[512];
    int n = InternalGetWindowText(hwnd, title, 512);
    return std::wstring(title, n > 0 ? n : 0);
}

// Tiêu đề cửa sổ có thuộc diện ngoại trừ không (vd tab console máy ảo ESXi trong trình duyệt).
bool IsTitleExcluded(HWND hwnd) {
    return !g_config.excludedTitles.empty() && ConfigManager::IsTitleExcluded(g_config, GetWindowTitle(hwnd));
}

bool IsForegroundExcluded() {
    static HWND s_hwnd = nullptr;
    static size_t s_count = (size_t)-1;
    static bool s_excluded = false;
    static bool s_own = false;
    HWND hwnd = GetForegroundWindow();
    if (hwnd != s_hwnd || g_config.excludedApps.size() != s_count) {
        s_hwnd = hwnd;
        s_count = g_config.excludedApps.size();
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        s_own = (pid == GetCurrentProcessId());
        s_excluded = !s_own && ConfigManager::IsAppExcluded(g_config, GetProcessName(hwnd));
    }
    // Tiêu đề đổi khi chuyển tab mà không đổi cửa sổ, nên kiểm tra ở mỗi phím.
    return s_excluded || (!s_own && IsTitleExcluded(hwnd));
}

// Theo dõi đổi tiêu đề của cửa sổ đang chọn (chuyển tab trình duyệt) để tự chuyển E/V.
HWINEVENTHOOK g_titleHook = nullptr;
void CALLBACK OnForegroundChanged(HWINEVENTHOOK hWinEventHook, DWORD event, HWND hwnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime);

void CALLBACK OnTitleChanged(HWINEVENTHOOK hWinEventHook, DWORD event, HWND hwnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime) {
    if (idObject == OBJID_WINDOW && idChild == CHILDID_SELF && hwnd && hwnd == GetForegroundWindow()) {
        OnForegroundChanged(hWinEventHook, EVENT_SYSTEM_FOREGROUND, hwnd, idObject, idChild, dwEventThread, dwmsEventTime);
    }
}

void WatchTitleOf(HWND hwnd) {
    if (g_titleHook) { UnhookWinEvent(g_titleHook); g_titleHook = nullptr; }
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    // Chỉ nghe tiến trình đang được chọn, để không nhận sự kiện của cả hệ thống.
    if (pid && pid != GetCurrentProcessId()) {
        g_titleHook = SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE, nullptr, OnTitleChanged, pid, 0, WINEVENT_OUTOFCONTEXT);
    }
}

void CALLBACK OnForegroundChanged(HWINEVENTHOOK hWinEventHook, DWORD event, HWND hwnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime) {
    if (hwnd && event == EVENT_SYSTEM_FOREGROUND) {
        if (hWinEventHook != g_titleHook) WatchTitleOf(hwnd);
        std::wstring exeName = GetProcessName(hwnd);
        if (!exeName.empty()) {
            bool shouldBeDisabled = ConfigManager::IsAppDisabled(g_config, exeName) || IsTitleExcluded(hwnd);
            if (shouldBeDisabled && g_enabled) {
                g_enabled = false;
                UpdateTrayIcon();
                g_engine.ResetFull();
            } else if (!shouldBeDisabled && !g_enabled) {
                g_enabled = true;
                UpdateTrayIcon();
                g_engine.ResetFull();
            }
        }
    }
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_TRAYICON:
        if (LOWORD(lParam) == WM_LBUTTONDBLCLK) {
            ShowSettings();
        } else if (LOWORD(lParam) == WM_LBUTTONUP) {
            // LBUTTONUP can toggle or show settings? Double click is better for settings.
            // Let's keep toggle on single click like minimal
            Toggle();
        } else if (LOWORD(lParam) == WM_RBUTTONUP) {
            POINT pt;
            GetCursorPos(&pt);
            ShowContextMenu(pt);
        }
        break;
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDM_TOGGLE: Toggle(); break;
        case IDM_SETTINGS: ShowSettings(); break;
        case IDM_OPEN_DICT:
            // Mở bằng Notepad; sửa xong cần khởi động lại Zonkey để nạp lại.
            ShellExecuteW(hWnd, L"open", L"notepad.exe", TechDictionary::UserPath().c_str(), nullptr, SW_SHOWNORMAL);
            break;
        case IDM_AUTOSTART: ToggleAutoStart(); break;
        case IDM_RESTART_ADMIN:
            if (RestartAsAdmin(hWnd)) {
                Shell_NotifyIconW(NIM_DELETE, &g_nid);
                PostQuitMessage(0);
            }
            break;
        case IDM_EXIT:
            PostQuitMessage(0);
            break;
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProcW(hWnd, message, wParam, lParam);
    }
    return 0;
}

Cay::KeyCode MapVKToKeyCode(DWORD vk) {
    if (vk >= 'A' && vk <= 'Z') return (Cay::KeyCode)vk;
    switch (vk) {
        case VK_BACK: return Cay::KeyCode::Backspace;
        case VK_ESCAPE: return Cay::KeyCode::Escape;
        case VK_RETURN: return Cay::KeyCode::Enter;
        case VK_TAB: return Cay::KeyCode::Tab;
        case VK_SPACE: return Cay::KeyCode::Space;
        case VK_LEFT: return Cay::KeyCode::Left;
        case VK_RIGHT: return Cay::KeyCode::Right;
        case VK_UP: return Cay::KeyCode::Up;
        case VK_DOWN: return Cay::KeyCode::Down;
        case VK_HOME: return Cay::KeyCode::Home;
        case VK_END: return Cay::KeyCode::End;
        case VK_PRIOR: return Cay::KeyCode::PageUp;
        case VK_NEXT: return Cay::KeyCode::PageDown;
        case VK_DELETE: return Cay::KeyCode::Delete;
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: case VK_CAPITAL: return Cay::KeyCode::Shift;
        default: return Cay::KeyCode::Unknown;
    }
}

// Phím dấu câu (hook không dịch ra ký tự): 1 = kết thúc từ, 2 = dấu nháy đơn, 0 = không phải dấu câu.
// Số khi giữ Shift (! @ # $ % ^ & * ( )) cũng là dấu câu.
int PunctuationBoundary(DWORD vk, wchar_t character, bool shift) {
    if (character != 0) return 0;
    if (vk >= '0' && vk <= '9') return shift ? 1 : 0;
    switch (vk) {
        case VK_OEM_7: return shift ? 1 : 2; // ' hoặc "
        case VK_OEM_1: case VK_OEM_PLUS: case VK_OEM_COMMA: case VK_OEM_MINUS: case VK_OEM_PERIOD:
        case VK_OEM_2: case VK_OEM_3: case VK_OEM_4: case VK_OEM_5: case VK_OEM_6: case VK_OEM_102:
            return 1;
        default: return 0;
    }
}

void OnKeyDownHook(CayIME::InputHookManager* sender, CayIME::HookKeyEventArgs& e) {
    if (e.extraInfo == CayIME::InputInjector::MAGIC_EXTRA_INFO) return;

    // Ứng dụng ngoại trừ (vd Remote Desktop, mRemoteNG): để nguyên mọi phím, kể cả phím tắt
    // bật/tắt, để bộ gõ trên máy từ xa nhận được.
    if (!g_capturingHotkey && IsForegroundExcluded()) {
        g_engine.ResetFull();
        return;
    }

    bool isCtrlPressed = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    bool isAltPressed  = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
    bool isWinPressed  = (GetAsyncKeyState(VK_LWIN) & 0x8000) != 0 || (GetAsyncKeyState(VK_RWIN) & 0x8000) != 0;
    bool isShiftPressed = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

    // Bắt phím tắt nếu đang ở chế độ capture
    if (g_capturingHotkey) {
        if (e.keyCode != VK_CONTROL && e.keyCode != VK_LCONTROL && e.keyCode != VK_RCONTROL &&
            e.keyCode != VK_SHIFT && e.keyCode != VK_LSHIFT && e.keyCode != VK_RSHIFT &&
            e.keyCode != VK_MENU && e.keyCode != VK_LMENU && e.keyCode != VK_RMENU &&
            e.keyCode != VK_LWIN && e.keyCode != VK_RWIN) {
            
            g_config.ctrl = isCtrlPressed;
            g_config.shift = isShiftPressed;
            g_config.alt = isAltPressed;
            g_config.win = isWinPressed;
            g_config.vkCode = e.keyCode;
            
            ConfigManager::SaveConfig(g_config);
            g_capturingHotkey = false;
            
            if (g_hDlg) {
                SetDlgItemTextW(g_hDlg, IDC_TXT_HOTKEY, GetHotkeyString().c_str());
            }
            UpdateTrayIcon();
            e.handled = true;
            return;
        }
    }

    // Kiểm tra xem có đúng phím tắt bật/tắt không
    bool matchCtrl = (g_config.ctrl == isCtrlPressed);
    bool matchShift = (g_config.shift == isShiftPressed);
    bool matchAlt = (g_config.alt == isAltPressed);
    bool matchWin = (g_config.win == isWinPressed);
    
    // Nếu hotkey chỉ là modifier (ví dụ Ctrl+Shift) thì vkCode = 0
    if (g_config.vkCode == 0) {
        // Chờ nhả phím (KeyUp) để thực thi toggle với modifier only
    } else {
        // Phím có vkCode cụ thể
        if (matchCtrl && matchShift && matchAlt && matchWin && e.keyCode == g_config.vkCode) {
            Toggle();
            e.handled = true;
            return;
        }
    }

    if (isCtrlPressed || isAltPressed || isWinPressed) {
        g_engine.ResetFull();
        return;
    }

    if (!g_enabled) return;

    Cay::KeyEvent ce;
    ce.keyCode = MapVKToKeyCode(e.keyCode);
    ce.character = e.character;
    ce.handled = false;
    ce.boundary = PunctuationBoundary(e.keyCode, e.character, isShiftPressed);
    g_engine.OnKeyDown(ce);
    if (ce.handled) e.handled = true;
}

void OnKeyUpHook(CayIME::InputHookManager* sender, CayIME::HookKeyEventArgs& e) {
    if (e.extraInfo == CayIME::InputInjector::MAGIC_EXTRA_INFO) return;
    if (!g_capturingHotkey && IsForegroundExcluded()) return;

    bool isCtrlPressed = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    bool isAltPressed  = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
    bool isWinPressed  = (GetAsyncKeyState(VK_LWIN) & 0x8000) != 0 || (GetAsyncKeyState(VK_RWIN) & 0x8000) != 0;
    bool isShiftPressed = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

    if (g_capturingHotkey) {
        // Nếu nhả một phím modifier, ta coi như người dùng muốn gán phím tắt chỉ gồm các modifier
        bool wasCtrl = (e.keyCode == VK_CONTROL || e.keyCode == VK_LCONTROL || e.keyCode == VK_RCONTROL);
        bool wasShift = (e.keyCode == VK_SHIFT || e.keyCode == VK_LSHIFT || e.keyCode == VK_RSHIFT);
        bool wasAlt = (e.keyCode == VK_MENU || e.keyCode == VK_LMENU || e.keyCode == VK_RMENU);
        bool wasWin = (e.keyCode == VK_LWIN || e.keyCode == VK_RWIN);
        
        if (wasCtrl || wasShift || wasAlt || wasWin) {
            g_config.ctrl = isCtrlPressed || wasCtrl;
            g_config.shift = isShiftPressed || wasShift;
            g_config.alt = isAltPressed || wasAlt;
            g_config.win = isWinPressed || wasWin;
            g_config.vkCode = 0; // Không có phím thường
            
            // Chỉ lưu nếu có ít nhất 1 modifier
            if (g_config.ctrl || g_config.shift || g_config.alt || g_config.win) {
                ConfigManager::SaveConfig(g_config);
                g_capturingHotkey = false;
                
                if (g_hDlg) {
                    SetDlgItemTextW(g_hDlg, IDC_TXT_HOTKEY, GetHotkeyString().c_str());
                }
                UpdateTrayIcon();
            }
            e.handled = true;
            return;
        }
    }

    // Toggle on modifier release if vkCode == 0
    if (g_config.vkCode == 0) {
        bool wasCtrl = (e.keyCode == VK_CONTROL || e.keyCode == VK_LCONTROL || e.keyCode == VK_RCONTROL);
        bool wasShift = (e.keyCode == VK_SHIFT || e.keyCode == VK_LSHIFT || e.keyCode == VK_RSHIFT);
        bool wasAlt = (e.keyCode == VK_MENU || e.keyCode == VK_LMENU || e.keyCode == VK_RMENU);
        bool wasWin = (e.keyCode == VK_LWIN || e.keyCode == VK_RWIN);
        
        if ((wasCtrl && g_config.ctrl && isShiftPressed == g_config.shift && isAltPressed == g_config.alt && isWinPressed == g_config.win) ||
            (wasShift && g_config.shift && isCtrlPressed == g_config.ctrl && isAltPressed == g_config.alt && isWinPressed == g_config.win) ||
            (wasAlt && g_config.alt && isCtrlPressed == g_config.ctrl && isShiftPressed == g_config.shift && isWinPressed == g_config.win) ||
            (wasWin && g_config.win && isCtrlPressed == g_config.ctrl && isShiftPressed == g_config.shift && isAltPressed == g_config.alt)) 
        {
            Toggle();
            return;
        }
    }

    if (!g_enabled) return;
    Cay::KeyEvent ce;
    ce.keyCode = MapVKToKeyCode(e.keyCode);
    ce.character = e.character;
    ce.handled = false;
    g_engine.OnKeyUp(ce);
    if (ce.handled) e.handled = true;
}

void OnMouseClickHook(CayIME::InputHookManager* sender) {
    g_engine.ResetFull();
}

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR lpCmdLine, int nCmdShow) {
    // Kiểm tra single instance
    wchar_t mutexName[256];
    wchar_t userName[256];
    DWORD userNameLen = 256;
    GetUserNameW(userName, &userNameLen);
    wsprintfW(mutexName, L"Global\\Zonkey_%s", userName);
    
    g_hMutex = CreateMutexW(nullptr, TRUE, mutexName);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxW(nullptr, L"Zonkey \u0111ang ch\u1ea1y!", L"Th\u00f4ng b\x00e1o", MB_OK | MB_ICONINFORMATION);
        CloseHandle(g_hMutex);
        return 0;
    }

    // Đọc cấu hình sớm: "Luôn chạy quyền admin" cần biết trước khi làm gì khác, tự khởi động cũng dựa vào nó.
    g_config = ConfigManager::LoadConfig();
    if (g_config.runAsAdmin && !IsElevated() && RestartAsAdmin(nullptr)) return 0;

    // Nâng priority
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);

    // Khởi tạo data (Đã xóa vì data là static)
    g_iconOn = CreateTrayIcon(L"V", RGB(0, 220, 90));     // tiếng Việt: V xanh lá
    g_iconOff = CreateTrayIcon(L"E", RGB(255, 255, 255)); // tiếng Anh: E trắng

    // Register Message-Only Window Class
    WNDCLASSEXW wcex = { 0 };
    wcex.cbSize = sizeof(WNDCLASSEX);
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInstance;
    wcex.lpszClassName = L"ZonkeyMessageWindowClass";
    RegisterClassExW(&wcex);

    g_hWnd = CreateWindowExW(0, L"ZonkeyMessageWindowClass", L"ZonkeyMessageWindow", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, hInstance, nullptr);

    // Setup Tray
    g_nid.cbSize = sizeof(NOTIFYICONDATAW);
    g_nid.hWnd = g_hWnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    UpdateTrayIcon(true);

    // Check first launch
    HKEY hKeyFirst;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"SOFTWARE\\Zonkey", 0, KEY_READ, &hKeyFirst) != ERROR_SUCCESS) {
        if (MessageBoxW(nullptr, L"Bạn có muốn Zonkey tự động chạy khi khởi động máy không?", L"Zonkey - Lần chạy đầu tiên", MB_YESNO | MB_ICONQUESTION) == IDYES) {
            if (!IsAutoStart()) ToggleAutoStart();
        }
        HKEY hKeyWrite;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, L"SOFTWARE\\Zonkey", 0, nullptr, 0, KEY_WRITE, nullptr, &hKeyWrite, nullptr) == ERROR_SUCCESS) {
            DWORD val = 1;
            RegSetValueExW(hKeyWrite, L"FirstLaunch", 0, REG_DWORD, (const BYTE*)&val, sizeof(val));
            RegCloseKey(hKeyWrite);
        }
    } else {
        RegCloseKey(hKeyFirst);
    }
    SyncAutoStartPath();

    // Shortcut trên Desktop (sau khối "lần chạy đầu" ở trên, vì khối đó dựa vào việc
    // khoá registry SOFTWARE\Zonkey chưa tồn tại).
    Shortcut::CreateOnDesktopOnce();

    g_engine.allowExtraInitials = g_config.extraInitials;

    // Bắt đầu Hooks
    g_hookManager = new CayIME::InputHookManager();
    g_hookManager->KeyDown = OnKeyDownHook;
    g_hookManager->KeyUp = OnKeyUpHook;
    g_engine.OnInjectText = CayIME::InputInjector::ReplaceText;
    g_engine.OnMacroLookup = MacroLookupCallback;
    TechDictionary::LoadBundled();
    SpellFix::LoadBundled();
    g_engine.OnEnglishWord = SpellFix::IsWordLookup;
    g_engine.OnSpellFix = g_config.spellFix ? SpellFix::Lookup : nullptr;
    TechDictionary::PrepareUserFile(TechDictionary::AppDir());
    TechDictionary::ApplyUserFile(TechDictionary::UserPath());
    g_engine.OnDictLookup = TechDictionary::Contains;
    g_engine.OnContextLookup = TechDictionary::ContainsPair;
    g_engine.OnMeaninglessLookup = TechDictionary::IsMeaningless;
    g_hookManager->MouseClick = OnMouseClickHook;

    // Theo dõi cửa sổ Foreground
    g_winEventHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, OnForegroundChanged, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    // Áp dụng ngay cho cửa sổ đang mở lúc Zonkey khởi động (và bắt đầu theo dõi tiêu đề của nó).
    if (HWND fg = GetForegroundWindow()) {
        OnForegroundChanged(g_winEventHook, EVENT_SYSTEM_FOREGROUND, fg, OBJID_WINDOW, CHILDID_SELF, 0, 0);
    }

    // Message Loop
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        if (!g_hDlg || !IsDialogMessage(g_hDlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    // Cleanup
    if (g_winEventHook) {
        UnhookWinEvent(g_winEventHook);
    }
    if (g_titleHook) {
        UnhookWinEvent(g_titleHook);
    }
    delete g_hookManager;
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
    DestroyWindow(g_hWnd);
    DestroyIcon(g_iconOn);
    DestroyIcon(g_iconOff);
    if (g_hMutex) {
        ReleaseMutex(g_hMutex);
        CloseHandle(g_hMutex);
    }

    return (int)msg.wParam;
}


