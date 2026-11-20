#include "TechDictionary.h"

#include <unordered_set>

namespace TechDictionary {

static const size_t kMaxWordLen = 63; // engine buffer là 64

static std::unordered_set<std::wstring> g_words;

void ForEachWord(const std::string& utf8, const std::function<void(const std::wstring&, bool)>& fn) {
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

        size_t len = b - a;
        if (len == 0 || len > kMaxWordLen) continue;

        std::wstring word;
        for (size_t i = a; i < b; i++) {
            char c = utf8[i];
            if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
            if (c < 'a' || c > 'z') { word.clear(); break; }
            word.push_back((wchar_t)c);
        }
        if (!word.empty()) fn(word, remove);
    }
}

void ApplyUserText(const std::string& utf8) {
    ForEachWord(utf8, [](const std::wstring& w, bool remove) {
        if (remove) g_words.erase(w); else g_words.insert(w);
    });
}

void LoadFromText(const std::string& utf8) {
    g_words.clear();
    ForEachWord(utf8, [](const std::wstring& w, bool remove) {
        if (!remove) g_words.insert(w);
    });
}

bool Contains(const wchar_t* word, int len) {
    if (!word || len <= 0) return false;
    return g_words.find(std::wstring(word, (size_t)len)) != g_words.end();
}

int Count() {
    return (int)g_words.size();
}

} // namespace TechDictionary
