// Tự sửa lỗi gõ tiếng Anh: phần thuật toán dùng chung cho Windows và macOS.
// LoadBundled() do từng nền tảng định nghĩa (đọc danh sách từ nhúng trong file chạy).
#include "SpellFix.h"

#include <cwchar>
#include <unordered_map>

namespace SpellFix {

// Từ -> độ thông dụng (0 = thông dụng, 1 = ít dùng). Số nhỏ thắng khi phân xử ứng viên.
static std::unordered_map<std::wstring, unsigned char> g_words;

void LoadFromText(const std::string& utf8) {
    g_words.clear();
    unsigned char rank = 0;
    size_t pos = 0;
    while (pos < utf8.size()) {
        size_t end = utf8.find('\n', pos);
        if (end == std::string::npos) end = utf8.size();
        size_t b = end;
        while (b > pos && (utf8[b - 1] == '\r' || utf8[b - 1] == ' ')) b--;
        std::string line = utf8.substr(pos, b - pos);
        pos = end + 1;

        if (line.empty()) continue;
        if (line[0] == '#') { if (line.compare(0, 3, "#--") == 0) rank = 1; continue; }

        std::wstring w;
        for (char c : line) {
            if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
            if (c < 'a' || c > 'z') { w.clear(); break; }
            w.push_back((wchar_t)c);
        }
        if (!w.empty() && g_words.find(w) == g_words.end()) g_words[w] = rank;
    }
}

static bool InList(const std::wstring& w) {
    return g_words.find(w) != g_words.end();
}

static bool EndsWith(const std::wstring& w, const wchar_t* tail) {
    size_t n = wcslen(tail);
    return w.size() > n && w.compare(w.size() - n, n, tail) == 0;
}

// Danh sách từ chỉ có chính tả Mỹ: đổi chính tả Anh sang Mỹ theo quy tắc rồi tra lại
// (colour -> color, realise -> realize, theatre -> theater, travelled -> traveled, learnt -> learned).
// Cũng nhận văn nói bỏ g: comin -> coming.
static bool IsVariantOfWord(const std::wstring& w) {
    if (w.size() < 4) return false;
    auto replaceAt = [&](size_t i, size_t len, const wchar_t* with) {
        std::wstring t = w; t.replace(i, len, with); return InList(t);
    };
    for (size_t i = 1; i + 2 < w.size() + 1; i++) {
        if (w.compare(i, 3, L"our") == 0 && replaceAt(i, 3, L"or")) return true;           // colour, behaviour
        if (w.compare(i, 2, L"is") == 0 && i + 2 < w.size() &&
            (w[i + 2] == L'e' || w[i + 2] == L'a' || w[i + 2] == L'i') && replaceAt(i, 2, L"iz")) return true;  // realise, organisation
        if (w.compare(i, 2, L"ll") == 0 && i + 2 < w.size() && wcschr(L"aeiou", w[i - 1]) &&
            (w[i + 2] == L'e' || w[i + 2] == L'i' || w[i + 2] == L'o') && replaceAt(i, 2, L"l")) return true;  // travelled, marvellous (untill vẫn được sửa)
    }
    if (EndsWith(w, L"tre") && replaceAt(w.size() - 3, 3, L"ter")) return true;          // theatre, metre
    if (EndsWith(w, L"tres") && replaceAt(w.size() - 4, 4, L"ters")) return true;        // kilometres
    if (EndsWith(w, L"ence") && replaceAt(w.size() - 4, 4, L"ense")) return true;        // defence, licence
    if (EndsWith(w, L"ogue") && replaceAt(w.size() - 4, 4, L"og")) return true;          // catalogue
    if (EndsWith(w, L"dgement") && replaceAt(w.size() - 5, 1, L"")) return true;         // judgement
    if (EndsWith(w, L"t") && replaceAt(w.size() - 1, 1, L"ed")) return true;             // learnt, spelt
    if (EndsWith(w, L"in") && InList(w + L"g")) return true;                             // comin, tryin
    // Viết tắt không gõ dấu nháy: wasnt, didnt, havent (was, did, have + n't); theyre, youre.
    if (EndsWith(w, L"nt") && InList(w.substr(0, w.size() - 2))) return true;
    if (w == L"theyre" || w == L"youre" || w == L"weve" || w == L"theyve" || w == L"youve") return true;
    return false;
}

bool IsWord(const std::wstring& lowerWord) {
    return InList(lowerWord) || IsVariantOfWord(lowerWord);
}

// Gõ nhầm chữ a thành chữ b có hợp lý không: hai phím cạnh nhau trên bàn phím QWERTY (trượt tay),
// hoặc cùng là nguyên âm (nhầm chính tả: definately). Loại các thay thế vô lý như recieve -> relieve.
static bool LikelySwap(wchar_t a, wchar_t b) {
    static const char* rows[] = { "qwertyuiop", "asdfghjkl", "zxcvbnm" };
    auto pos = [](wchar_t ch, int& r, int& c) {
        for (r = 0; r < 3; r++) for (c = 0; rows[r][c]; c++) if (rows[r][c] == ch) return true;
        return false;
    };
    auto vowel = [](wchar_t ch) { return ch == L'a' || ch == L'e' || ch == L'i' || ch == L'o' || ch == L'u' || ch == L'y'; };
    if (vowel(a) && vowel(b)) return true;
    int ra, ca, rb, cb;
    if (!pos(a, ra, ca) || !pos(b, rb, cb)) return false;
    // Hàng dưới lệch nửa phím: so cột theo vị trí thật (hàng 1 lệch +0.5, hàng 2 lệch +1).
    int xa = ca * 2 + ra, xb = cb * 2 + rb;
    return (ra == rb && (xa - xb == 2 || xb - xa == 2)) ||
           (ra != rb && (ra - rb == 1 || rb - ra == 1) && (xa - xb <= 1 && xb - xa <= 1));
}

std::wstring Suggest(const std::wstring& w) {
    if (w.size() < 2 || IsWord(w)) return std::wstring();

    std::wstring best;
    int bestRank = 99;
    int bestCount = 0;
    auto consider = [&](const std::wstring& cand) {
        auto it = g_words.find(cand);
        if (it == g_words.end() || cand == best) return;
        if (it->second < bestRank) { best = cand; bestRank = it->second; bestCount = 1; }
        else if (it->second == bestRank) bestCount++;
    };

    // Luật dè dặt cho người gõ kỹ thuật (đo trên tên lệnh, phần mềm, viết tắt):
    // - không đụng chữ đầu (dbeaver -> beaver, sftp -> ftp, caddy -> daddy là sai);
    // - không thêm chữ vào cuối (repos -> repose, util -> utils).
    const size_t n = w.size();
    for (size_t i = 1; i < n; i++) {                       // thừa một chữ
        consider(w.substr(0, i) + w.substr(i + 1));
    }
    for (size_t i = 1; i + 1 < n; i++) {                   // đảo hai chữ cạnh nhau
        std::wstring t = w; std::swap(t[i], t[i + 1]); consider(t);
    }
    for (size_t i = 1; i < n; i++) {                       // nhầm một chữ: phím cạnh nhau, hoặc nguyên âm thay nguyên âm
        for (wchar_t c = L'a'; c <= L'z'; c++) {
            if (c == w[i] || !LikelySwap(w[i], c)) continue;
            std::wstring t = w; t[i] = c; consider(t);
        }
    }
    for (size_t i = 1; i < n; i++) {                       // thiếu một chữ (không thêm vào cuối)
        for (wchar_t c = L'a'; c <= L'z'; c++) {
            consider(w.substr(0, i) + c + w.substr(i));
        }
    }
    // Nhiều ứng viên cùng độ thông dụng: không chắc, để nguyên.
    return bestCount == 1 ? best : std::wstring();
}

const wchar_t* Lookup(const wchar_t* lowerWord, int len) {
    static std::wstring s_result;
    if (!lowerWord || len <= 0) return nullptr;
    s_result = Suggest(std::wstring(lowerWord, (size_t)len));
    return s_result.empty() ? nullptr : s_result.c_str();
}

bool IsWordLookup(const wchar_t* lowerWord, int len) {
    return lowerWord && len > 0 && IsWord(std::wstring(lowerWord, (size_t)len));
}

int Count() {
    return (int)g_words.size();
}

} // namespace SpellFix
