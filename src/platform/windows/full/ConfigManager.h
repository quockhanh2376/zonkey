#pragma once

#include <string>
#include <vector>
#include <unordered_map>

struct ConfigData {
    // 0 = None, VK codes for modifiers and key
    bool ctrl = true;
    bool shift = true;
    bool alt = false;
    bool win = false;
    unsigned int vkCode = 0; // 0 means no specific key, just modifiers like Ctrl+Shift

    // Macro dictionary (trigger -> replacement)
    std::unordered_map<std::wstring, std::wstring> macros;
    
    // App exception state
    bool autoRememberApp = true;
    // Tự nhớ: ứng dụng người dùng đã tắt bằng phím tắt. Zonkey tắt ở đó, phím tắt vẫn bật lại được.
    std::vector<std::wstring> disabledApps;
    // Ngoại trừ: ứng dụng người dùng tự thêm (vd mRemoteNG, Remote Desktop). Zonkey để nguyên
    // mọi phím, kể cả phím tắt bật/tắt, để bộ gõ ở máy từ xa nhận được.
    std::vector<std::wstring> excludedApps;
    // Ngoại trừ theo tiêu đề cửa sổ (chứa chuỗi này, không phân biệt hoa thường): cho các tab
    // trình duyệt cần phím vật lý, vd console máy ảo ESXi. Hành xử như ứng dụng ngoại trừ.
    std::vector<std::wstring> excludedTitles;
    
    // Engine options (tự khôi phục từ tiếng Anh luôn bật, không còn tuỳ chọn)
    // f, j, w, z làm phụ âm đầu (zui zẻ, fải, jờ). Mặc định tắt để không ảnh hưởng gõ tiếng Anh.
    bool extraInitials = false;
    // Tự sửa lỗi gõ tiếng Anh (conect -> connect). Mặc định bật.
    bool spellFix = true;
    // Luôn chạy quyền admin: gõ được trong cửa sổ Admin (Terminal, PowerShell). Tự khởi động qua Task Scheduler.
    bool runAsAdmin = false;
};

class ConfigManager {
public:
    static ConfigData LoadConfig();
    static void SaveConfig(const ConfigData& data);

    // Đọc cấu hình từ nội dung file (đã chuyển sang UTF-16).
    static ConfigData ParseConfig(const std::wstring& text);

    // Không phân biệt hoa thường.
    static bool InList(const std::vector<std::wstring>& list, const std::wstring& exeName);
    // Zonkey tắt trong ứng dụng này (tự nhớ hoặc ngoại trừ).
    static bool IsAppDisabled(const ConfigData& data, const std::wstring& exeName);
    // Ứng dụng ngoại trừ: để nguyên mọi phím, kể cả phím tắt.
    static bool IsAppExcluded(const ConfigData& data, const std::wstring& exeName);
    // Trình duyệt: không bao giờ tự nhớ (mỗi tab một nhu cầu; tab đặc biệt dùng excludedTitles).
    static bool IsBrowser(const std::wstring& exeName);
    // Không bao giờ nằm trong danh sách tự nhớ: trình duyệt và chính Zonkey.
    static bool IsNeverRemembered(const std::wstring& exeName);
    // Tiêu đề cửa sổ có chứa một chuỗi trong excludedTitles không.
    static bool IsTitleExcluded(const ConfigData& data, const std::wstring& title);
    
private:
    static std::wstring GetConfigPath();
};
