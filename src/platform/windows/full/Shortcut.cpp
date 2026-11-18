#include "Shortcut.h"

#include <windows.h>
#include <shlobj.h>

namespace Shortcut {

bool Create(const std::wstring& lnkPath, const std::wstring& targetExe) {
    bool saved = false;
    HRESULT init = CoInitialize(nullptr);

    IShellLinkW* link = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&link))) {
        link->SetPath(targetExe.c_str());
        size_t slash = targetExe.find_last_of(L"\\/");
        if (slash != std::wstring::npos) link->SetWorkingDirectory(targetExe.substr(0, slash).c_str());
        link->SetDescription(L"Zonkey - Bộ gõ tiếng Việt cho dân kỹ thuật");

        IPersistFile* file = nullptr;
        if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, (void**)&file))) {
            saved = SUCCEEDED(file->Save(lnkPath.c_str(), TRUE));
            file->Release();
        }
        link->Release();
    }

    if (SUCCEEDED(init)) CoUninitialize();
    return saved;
}

void CreateOnDesktopOnce() {
    HKEY hKey;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"SOFTWARE\\Zonkey", 0, nullptr, 0, KEY_READ | KEY_WRITE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) return;

    DWORD done = 0, size = sizeof(done);
    RegQueryValueExW(hKey, L"DesktopShortcut", nullptr, nullptr, (BYTE*)&done, &size);
    if (!done) {
        wchar_t exePath[MAX_PATH], desktop[MAX_PATH];
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, desktop))) {
            if (Create(std::wstring(desktop) + L"\\Zonkey.lnk", exePath)) {
                done = 1;
                RegSetValueExW(hKey, L"DesktopShortcut", 0, REG_DWORD, (const BYTE*)&done, sizeof(done));
            }
        }
    }
    RegCloseKey(hKey);
}

} // namespace Shortcut
