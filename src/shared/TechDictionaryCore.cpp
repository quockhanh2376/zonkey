#include "TechDictionary.h"

#include <unordered_set>

namespace TechDictionary {

static const size_t kMaxWordLen = 63; // engine buffer là 64

static std::unordered_set<std::wstring> g_words;
static std::unordered_set<std::wstring> g_pairs; // "chữ trước" + ' ' + "từ"
static std::unordered_set<std::wstring> g_meaningless; // chữ Việt vô nghĩa: tến, óp

// Gọi fn(dòng đã cắt khoảng trắng hai đầu và dấu '-' đầu dòng, bỏ) cho mỗi dòng không rỗng, không phải ghi chú.
static void ForEachLine(const std::string& utf8, const std::function<void(const std::string&, bool)>& fn) {
    size_t pos = 0;
    if (utf8.compare(0, 3, "\xEF\xBB\xBF") == 0) pos = 3; // BOM của Notepad

    while (pos < utf8.size()) {
        size_t end = utf8.find('\n', pos);
        if (end == std::string::npos) end = utf8.size();

        size_t a = pos, b = end;
        while (a < b && (utf8[a] == ' ' || utf8[a] == '\t' || utf8[a] == '\r')) a++;
        while (b > a && (utf8[b - 1] == ' ' || utf8[b - 1] == '\t' || utf8[b - 1] == '\r')) b--;
        pos = end + 1;

        if (a == b || utf8[a] == '#') continue;
        bool remove = (utf8[a] == '-');
        if (remove) {
            a++;
            while (a < b && (utf8[a] == ' ' || utf8[a] == '\t')) a++; // cho phép "- max"
        }
        if (a < b) fn(utf8.substr(a, b - a), remove);
    }
}

// Chữ a-z (chữ hoa đổi thành thường), tối đa 63 ký tự; không hợp lệ thì trả về rỗng.
static std::wstring AsciiWord(const std::string& s) {
    std::wstring word;
    if (s.empty() || s.size() > kMaxWordLen) return word;
    for (char c : s) {
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (c < 'a' || c > 'z') return std::wstring();
        word.push_back((wchar_t)c);
    }
    return word;
}

// Một chữ UTF-8 (chữ Việt có dấu được) sang wchar_t, chữ hoa A-Z đổi thành thường. Rỗng nếu không hợp lệ.
// shortcut: chữ hoa có dấu (Ổ, Ê) không được đổi thành thường; người dùng ghi chữ thường là đủ.
static std::wstring Utf8Word(const std::string& s) {
    std::wstring w;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        unsigned long u;
        int n;
        if (c < 0x80) { u = c; n = 1; }
        else if ((c & 0xE0) == 0xC0) { u = c & 0x1F; n = 2; }
        else if ((c & 0xF0) == 0xE0) { u = c & 0x0F; n = 3; }
        else return std::wstring();
        if (i + n > s.size()) return std::wstring();
        for (int k = 1; k < n; k++) {
            unsigned char cc = (unsigned char)s[i + k];
            if ((cc & 0xC0) != 0x80) return std::wstring();
            u = (u << 6) | (cc & 0x3F);
        }
        if (u <= L' ' || u == L'#') return std::wstring();
        if (u >= L'A' && u <= L'Z') u += 32;
        w.push_back((wchar_t)u);
        i += n;
    }
    if (w.size() > kMaxWordLen) return std::wstring();
    return w;
}

void ForEachWord(const std::string& utf8, const std::function<void(const std::wstring&, bool)>& fn) {
    ForEachLine(utf8, [&](const std::string& line, bool remove) {
        std::wstring word = AsciiWord(line);
        if (!word.empty()) fn(word, remove);
    });
}

void ForEachPair(const std::string& utf8, const std::function<void(const std::wstring&, bool)>& fn) {
    ForEachLine(utf8, [&](const std::string& line, bool remove) {
        size_t sp = line.find(' ');
        if (sp == std::string::npos || line.find(' ', sp + 1) != std::string::npos) return;
        std::string second = line.substr(sp + 1);
        std::wstring prev = Utf8Word(line.substr(0, sp)), word = (second == "*") ? L"*" : AsciiWord(second);
        if (!prev.empty() && !word.empty()) fn(prev + L' ' + word, remove);
    });
}

void ForEachMeaningless(const std::string& utf8, const std::function<void(const std::wstring&, bool)>& fn) {
    ForEachLine(utf8, [&](const std::string& line, bool remove) {
        bool accented = false;
        for (unsigned char c : line) if (c >= 0x80) accented = true;
        if (!accented) return;                                   // chữ a-z là từ của từ điển gõ kỹ thuật
        std::wstring w = Utf8Word(line);                         // có dấu cách thì Utf8Word trả về rỗng
        if (!w.empty()) fn(w, remove);
    });
}

void ApplyUserText(const std::string& utf8) {
    ForEachWord(utf8, [](const std::wstring& w, bool remove) {
        if (remove) g_words.erase(w); else g_words.insert(w);
    });
    ForEachPair(utf8, [](const std::wstring& p, bool remove) {
        if (remove) g_pairs.erase(p); else g_pairs.insert(p);
    });
    ForEachMeaningless(utf8, [](const std::wstring& m, bool remove) {
        if (remove) g_meaningless.erase(m); else g_meaningless.insert(m);
    });
}

void LoadFromText(const std::string& utf8) {
    g_words.clear();
    g_pairs.clear();
    g_meaningless.clear();
    ForEachWord(utf8, [](const std::wstring& w, bool remove) {
        if (!remove) g_words.insert(w);
    });
    ForEachPair(utf8, [](const std::wstring& p, bool remove) {
        if (!remove) g_pairs.insert(p);
    });
    ForEachMeaningless(utf8, [](const std::wstring& m, bool remove) {
        if (!remove) g_meaningless.insert(m);
    });
}

bool IsMeaningless(const wchar_t* text, int len) {
    if (!text || len <= 0 || g_meaningless.empty()) return false;
    return g_meaningless.find(std::wstring(text, (size_t)len)) != g_meaningless.end();
}

bool Contains(const wchar_t* word, int len) {
    if (!word || len <= 0) return false;
    return g_words.find(std::wstring(word, (size_t)len)) != g_words.end();
}

bool ContainsPair(const wchar_t* prev, int prevLen, const wchar_t* word, int wordLen, bool prevIsKeys) {
    if (!prev || !word || prevLen <= 0 || wordLen <= 0 || g_pairs.empty()) return false;
    std::wstring key(prev, (size_t)prevLen);
    key += L' ';
    size_t stem = key.size();
    key.append(word, (size_t)wordLen);
    if (g_pairs.find(key) != g_pairs.end()) return true;
    if (prevIsKeys) return false;  // "his" gõ ra "hí" (cười hí hí) không được kéo từ sau sang tiếng Anh
    key.resize(stem);
    key += L'*';
    return g_pairs.find(key) != g_pairs.end();
}

int Count() {
    return (int)g_words.size();
}

} // namespace TechDictionary
