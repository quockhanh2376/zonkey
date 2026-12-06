// Phần của TechDictionary chỉ có trên Windows: đọc file, tài nguyên nhúng, chuyển cấu hình cũ.
// Phần xử lý văn bản dùng chung nằm ở src/shared/TechDictionaryCore.cpp.
#include "TechDictionary.h"

#include <windows.h>
#include "resource.h"

namespace TechDictionary {

static std::string ReadWholeFile(const std::wstring& path) {
    std::string content;
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD size = GetFileSize(hFile, nullptr);
        if (size != INVALID_FILE_SIZE && size > 0) {
            content.resize(size);
            DWORD read = 0;
            if (!ReadFile(hFile, &content[0], size, &read, nullptr)) read = 0;
            content.resize(read);
        }
        CloseHandle(hFile);
    }
    return content;
}

void LoadFromFile(const std::wstring& path) {
    LoadFromText(ReadWholeFile(path));
}

void ApplyUserFile(const std::wstring& path) {
    ApplyUserText(ReadWholeFile(path));
}

bool LoadBundled() {
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_TECH_DICT), MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    if (!res) { LoadFromText(std::string()); return false; }
    HGLOBAL data = LoadResource(nullptr, res);
    const char* bytes = data ? (const char*)LockResource(data) : nullptr;
    if (!bytes) { LoadFromText(std::string()); return false; }
    LoadFromText(std::string(bytes, SizeofResource(nullptr, res)));
    return true;
}

static bool FileExists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

void PrepareUserFile(const std::wstring& dir) {
    const std::wstring dictPath = dir + L"zonkey-dict.txt";
    const std::wstring oldUserPath = dir + L"zonkey-dict-user.txt";

    // Bản <= 1.0.4 để danh sách có sẵn ở zonkey-dict.txt; nay danh sách đó nằm trong exe.
    static const char kOldHeader[] = "# Zonkey - từ điển gõ kỹ thuật";
    std::string existing = ReadWholeFile(dictPath);
    size_t start = (existing.compare(0, 3, "\xEF\xBB\xBF") == 0) ? 3 : 0;
    if (existing.compare(start, sizeof(kOldHeader) - 1, kOldHeader) == 0) {
        MoveFileExW(dictPath.c_str(), (dir + L"zonkey-dict.old.txt").c_str(), MOVEFILE_REPLACE_EXISTING);
    }
    if (FileExists(dictPath)) return;

    std::string text =
        "# Zonkey - từ điển của bạn\r\n"
        "# Zonkey đã có sẵn hơn 1.000 từ IT bên trong. File này để bạn thêm hoặc bỏ bớt.\r\n"
        "# Thêm từ: mỗi dòng một từ (chỉ chữ a-z), ví dụ:  mycompany\r\n"
        "# Bỏ một từ có sẵn (để gõ lại từ tiếng Việt trùng phím): thêm dấu trừ, ví dụ:  -max\r\n"
        "# Cặp chữ: từ sau luôn là tiếng Anh khi đứng ngay sau chữ trước, ví dụ:  tuổi teen   (hoặc  the *  cho mọi từ)\r\n"
        "# Chữ Việt vô nghĩa: một chữ có dấu mỗi dòng, gõ ra chữ đó thì trả về đúng phím đã gõ, ví dụ:  óp\r\n"
        "# Dòng bắt đầu bằng # là ghi chú. Sửa xong hãy khởi động lại Zonkey.\r\n";

    bool migrated = false;
    if (FileExists(oldUserPath)) {
        ForEachWord(ReadWholeFile(oldUserPath), [&](const std::wstring& w, bool remove) {
            if (remove) text += '-';
            for (wchar_t c : w) text += (char)c;
            text += "\r\n";
        });
        migrated = true;
    }

    HANDLE hFile = CreateFileW(dictPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    BOOL ok = WriteFile(hFile, text.data(), (DWORD)text.size(), &written, nullptr);
    CloseHandle(hFile);

    // Chỉ cất file cũ sau khi đã ghi xong file mới, để không bao giờ mất từ của người dùng.
    if (migrated && ok && written == text.size()) {
        MoveFileExW(oldUserPath.c_str(), (dir + L"zonkey-dict-user.old.txt").c_str(), MOVEFILE_REPLACE_EXISTING);
    }
}

std::wstring AppDir() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring p(path);
    size_t slash = p.find_last_of(L"\\/");
    return (slash == std::wstring::npos) ? std::wstring() : p.substr(0, slash + 1);
}

std::wstring UserPath() { return AppDir() + L"zonkey-dict.txt"; }

} // namespace TechDictionary
