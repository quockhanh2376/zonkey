#include "ConfigManager.h"
#include <windows.h>
#include <sstream>

std::wstring ConfigManager::GetConfigPath() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring p(path);
    size_t pos = p.find_last_of(L"\\/");
    if (pos != std::wstring::npos) {
        return p.substr(0, pos) + L"\\zonkey.dat";
    }
    return L"zonkey.dat";
}

// Chuyển UTF-8 sang UTF-16
std::wstring Utf8ToUtf16(const std::string& utf8) {
    if (utf8.empty()) return std::wstring();
    int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.length(), nullptr, 0);
    std::wstring result(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.length(), &result[0], size);
    return result;
}

// Chuyển UTF-16 sang UTF-8
std::string Utf16ToUtf8(const std::wstring& utf16) {
    if (utf16.empty()) return std::string();
    int size = WideCharToMultiByte(CP_UTF8, 0, utf16.c_str(), (int)utf16.length(), nullptr, 0, nullptr, nullptr);
    std::string result(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, utf16.c_str(), (int)utf16.length(), &result[0], size, nullptr, nullptr);
    return result;
}

ConfigData ConfigManager::LoadConfig() {
    std::wstring path = GetConfigPath();

    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        // Máy mới: ghi luôn zonkey.dat mặc định để người dùng thấy và chép sang máy khác được.
        ConfigData data = ParseConfig(L"");
        SaveConfig(data);
        return data;
    }
    
    DWORD fileSize = GetFileSize(hFile, nullptr);
    std::string content(fileSize, '\0');
    DWORD bytesRead;
    ReadFile(hFile, &content[0], fileSize, &bytesRead, nullptr);
    CloseHandle(hFile);
    
    return ParseConfig(Utf8ToUtf16(content));
}

ConfigData ConfigManager::ParseConfig(const std::wstring& text) {
    ConfigData data;
    bool hasExcludedSection = false;
    bool hasTitlesSection = false;

    // Parse đơn giản
    size_t pos = 0;
    int section = 0; // 1 = Hotkey, 2 = Macro, 3 = General, 4 = DisabledApps, 5 = ExcludedApps
    while (pos < text.length()) {
        size_t end = text.find(L'\n', pos);
        if (end == std::wstring::npos) end = text.length();
        
        std::wstring line = text.substr(pos, end - pos);
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        
        if (line == L"[Hotkeys]") section = 1;
        else if (line == L"[Macros]") section = 2;
        else if (line == L"[General]") section = 3;
        else if (line == L"[DisabledApps]") section = 4;
        else if (line == L"[ExcludedApps]") { section = 5; hasExcludedSection = true; }
        else if (line == L"[ExcludedTitles]") { section = 6; hasTitlesSection = true; }
        else if (!line.empty()) {
            size_t eq = line.find(L'=');
            if (eq != std::wstring::npos) {
                std::wstring key = line.substr(0, eq);
                std::wstring val = line.substr(eq + 1);
                
                if (section == 1) {
                    if (key == L"Ctrl") data.ctrl = (val == L"1");
                    else if (key == L"Shift") data.shift = (val == L"1");
                    else if (key == L"Alt") data.alt = (val == L"1");
                    else if (key == L"Win") data.win = (val == L"1");
                    else if (key == L"VK") data.vkCode = std::wcstoul(val.c_str(), nullptr, 10);
                } else if (section == 2) {
                    data.macros[key] = val;
                } else if (section == 3) {
                    if (key == L"AutoRememberApp") data.autoRememberApp = (val == L"1");
                    else if (key == L"ExtraInitials") data.extraInitials = (val == L"1");
                    else if (key == L"SpellFix") data.spellFix = (val == L"1");
                    else if (key == L"RunAsAdmin") data.runAsAdmin = (val == L"1");
                }
            } else if (section == 4) {
                data.disabledApps.push_back(line);
            } else if (section == 5) {
                data.excludedApps.push_back(line);
            } else if (section == 6) {
                data.excludedTitles.push_back(line);
            }
        }

        pos = end + 1;
    }

    // Chưa có mục [ExcludedApps]: máy mới (chưa có zonkey.dat) hoặc cấu hình của bản <= 1.0.6.
    // Dùng danh sách ngoại trừ mặc định; ứng dụng mặc định nằm nhầm ở danh sách tự nhớ được
    // chuyển sang, và bỏ chính Zonkey (do bản cũ tự nhớ nhầm). Đã có mục này thì tôn trọng
    // đúng như người dùng để lại (kể cả khi họ đã xoá ứng dụng mặc định).
    if (!hasExcludedSection) {
        // Ứng dụng ngoại trừ mặc định: thêm tên file .exe vào đây khi cần.
        static const wchar_t* kDefaultExcludedApps[] = { L"mstsc.exe", L"mRemoteNG.exe" };
        for (const wchar_t* app : kDefaultExcludedApps) data.excludedApps.push_back(app);

        std::vector<std::wstring> keep;
        for (const auto& app : data.disabledApps) {
            if (!InList(data.excludedApps, app) && !InList({ L"zonkey.exe" }, app)) keep.push_back(app);
        }
        data.disabledApps = keep;
    }

    // Mục bản cũ đã lỡ tự nhớ (firefox.exe sau khi chuyển E trong console ESXi, hay zonkey.exe): bỏ đi.
    {
        std::vector<std::wstring> keep;
        for (const auto& app : data.disabledApps) if (!IsNeverRemembered(app)) keep.push_back(app);
        data.disabledApps = keep;
    }

    // Chưa có mục [ExcludedTitles] (máy mới hoặc bản <= 1.0.8): dùng tiêu đề mặc định.
    if (!hasTitlesSection) {
        // Tiêu đề ngoại trừ mặc định: thêm chuỗi vào đây khi cần.
        static const wchar_t* kDefaultExcludedTitles[] = { L"Console - VMware ESXi" };
        for (const wchar_t* t : kDefaultExcludedTitles) data.excludedTitles.push_back(t);
    }

    return data;
}

bool ConfigManager::InList(const std::vector<std::wstring>& list, const std::wstring& exeName) {
    if (exeName.empty()) return false;
    for (const auto& app : list) {
        if (CompareStringOrdinal(app.c_str(), (int)app.size(), exeName.c_str(), (int)exeName.size(), TRUE) == CSTR_EQUAL)
            return true;
    }
    return false;
}

bool ConfigManager::IsAppDisabled(const ConfigData& data, const std::wstring& exeName) {
    return InList(data.disabledApps, exeName) || InList(data.excludedApps, exeName);
}

bool ConfigManager::IsAppExcluded(const ConfigData& data, const std::wstring& exeName) {
    return InList(data.excludedApps, exeName);
}

bool ConfigManager::IsBrowser(const std::wstring& exeName) {
    return InList({ L"firefox.exe", L"chrome.exe", L"msedge.exe", L"brave.exe", L"opera.exe", L"vivaldi.exe" }, exeName);
}

bool ConfigManager::IsNeverRemembered(const std::wstring& exeName) {
    return IsBrowser(exeName) || InList({ L"zonkey.exe" }, exeName);
}

bool ConfigManager::IsTitleExcluded(const ConfigData& data, const std::wstring& title) {
    if (title.empty()) return false;
    for (const auto& part : data.excludedTitles) {
        if (part.empty() || part.size() > title.size()) continue;
        for (size_t i = 0; i + part.size() <= title.size(); i++) {
            if (CompareStringOrdinal(title.c_str() + i, (int)part.size(), part.c_str(), (int)part.size(), TRUE) == CSTR_EQUAL)
                return true;
        }
    }
    return false;
}

void ConfigManager::SaveConfig(const ConfigData& data) {
    std::wstring path = GetConfigPath();
    
    std::wstring text = L"[Hotkeys]\r\n";
    text += L"Ctrl=" + std::wstring(data.ctrl ? L"1" : L"0") + L"\r\n";
    text += L"Shift=" + std::wstring(data.shift ? L"1" : L"0") + L"\r\n";
    text += L"Alt=" + std::wstring(data.alt ? L"1" : L"0") + L"\r\n";
    text += L"Win=" + std::wstring(data.win ? L"1" : L"0") + L"\r\n";
    text += L"VK=" + std::to_wstring(data.vkCode) + L"\r\n";
    
    text += L"\r\n[Macros]\r\n";
    for (const auto& pair : data.macros) {
        text += pair.first + L"=" + pair.second + L"\r\n";
    }
    
    text += L"\r\n[General]\r\n";
    text += L"AutoRememberApp=" + std::wstring(data.autoRememberApp ? L"1" : L"0") + L"\r\n";
    text += L"ExtraInitials=" + std::wstring(data.extraInitials ? L"1" : L"0") + L"\r\n";
    text += L"SpellFix=" + std::wstring(data.spellFix ? L"1" : L"0") + L"\r\n";
    text += L"RunAsAdmin=" + std::wstring(data.runAsAdmin ? L"1" : L"0") + L"\r\n";
    
    text += L"\r\n[DisabledApps]\r\n";
    for (const auto& app : data.disabledApps) {
        text += app + L"\r\n";
    }

    text += L"\r\n[ExcludedApps]\r\n";
    for (const auto& app : data.excludedApps) {
        text += app + L"\r\n";
    }

    text += L"\r\n[ExcludedTitles]\r\n";
    for (const auto& t : data.excludedTitles) {
        text += t + L"\r\n";
    }
    
    std::string utf8 = Utf16ToUtf8(text);
    
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD bytesWritten;
        WriteFile(hFile, utf8.c_str(), (DWORD)utf8.length(), &bytesWritten, nullptr);
        CloseHandle(hFile);
    }
}
