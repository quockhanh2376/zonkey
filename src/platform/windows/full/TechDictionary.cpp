#include "TechDictionary.h"

#include <windows.h>
#include <unordered_set>

namespace TechDictionary {

static const size_t kMaxWordLen = 63; // engine buffer là 64

static std::unordered_set<std::wstring> g_words;

static void AddFromText(const std::string& utf8) {
    size_t pos = 0;
    if (utf8.compare(0, 3, "\xEF\xBB\xBF") == 0) pos = 3; // BOM của Notepad

    while (pos < utf8.size()) {
        size_t end = utf8.find('\n', pos);
        if (end == std::string::npos) end = utf8.size();

        size_t a = pos, b = end;
        while (a < b && (utf8[a] == ' ' || utf8[a] == '\t' || utf8[a] == '\r')) a++;
        while (b > a && (utf8[b - 1] == ' ' || utf8[b - 1] == '\t' || utf8[b - 1] == '\r')) b--;
        pos = end + 1;

        size_t len = b - a;
        if (len == 0 || len > kMaxWordLen || utf8[a] == '#') continue;

        std::wstring word;
        for (size_t i = a; i < b; i++) {
            char c = utf8[i];
            if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
            if (c < 'a' || c > 'z') { word.clear(); break; }
            word.push_back((wchar_t)c);
        }
        if (!word.empty()) g_words.insert(word);
    }
}

void LoadFromText(const std::string& utf8) {
    g_words.clear();
    AddFromText(utf8);
}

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

void AddFromFile(const std::wstring& path) {
    AddFromText(ReadWholeFile(path));
}

void CreateUserFileIfMissing(const std::wstring& path) {
    // CREATE_NEW: thất bại nếu file đã có, nên không bao giờ ghi đè từ của người dùng.
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return;
    static const char text[] =
        "# Zonkey - từ điển riêng của bạn\r\n"
        "# Mỗi dòng một từ (chỉ chữ a-z). Từ ở đây được cộng thêm vào zonkey-dict.txt\r\n"
        "# và luôn hiện đúng như đã gõ. File này không bị ghi đè khi cập nhật Zonkey.\r\n"
        "# Sửa xong hãy khởi động lại Zonkey. Dòng bắt đầu bằng # là ghi chú.\r\n";
    DWORD written = 0;
    WriteFile(hFile, text, sizeof(text) - 1, &written, nullptr);
    CloseHandle(hFile);
}

static std::wstring NextToExe(const wchar_t* fileName) {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring p(path);
    size_t slash = p.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return fileName;
    return p.substr(0, slash + 1) + fileName;
}

std::wstring DefaultPath() { return NextToExe(L"zonkey-dict.txt"); }
std::wstring UserPath() { return NextToExe(L"zonkey-dict-user.txt"); }

bool Contains(const wchar_t* word, int len) {
    if (!word || len <= 0) return false;
    return g_words.find(std::wstring(word, (size_t)len)) != g_words.end();
}

int Count() {
    return (int)g_words.size();
}

} // namespace TechDictionary
