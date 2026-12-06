#include "CayEngine.h"

// ============================================================================
// CayEngine.cpp  –  Free-style Telex state machine (RULE 3)
//
// Tổng quan kiến trúc
// ---------------------
// Engine duy trì hai array song song:
//   _buffer[_bufferCount]  – mọi phím thô user đã gõ
//   _text[_textLen]        – Unicode output đã được inject đến hiện tại
//
// Trên mỗi keydown engine:
//   1. Kiểm tra các phím đặc biệt/control (Backspace, Escape, Space, etc.)
//   2. Thử áp dụng phím như modifier dấu mũ đôi.
//   3. Thử áp dụng phím như modifier dấu mũ/dấu ngắn ('w').
//   4. Thử áp dụng phím như dấu thanh (s/f/r/x/j/z).
//   5. Fallback về thêm ký tự như chữ cái thuần.
//
// Sau mỗi mutation, _text đã được update được inject qua InputInjector::ReplaceText.
// ============================================================================

namespace Cay {

// ---------------------------------------------------------------------------
// Static helpers - Helper static
// ---------------------------------------------------------------------------
bool TelexEngine::IsAlpha(wchar_t ch) {
    return (ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z');
}

wchar_t TelexEngine::ToLowerViet(wchar_t c) {
    if (c >= L'A' && c <= L'Z') return c + 32;
    if (c >= 0x00C0 && c <= 0x00DD && c != 0x00D7) return c + 0x20; // Latin-1
    if (c == 0x01AF) return 0x01B0; // Ư -> ư
    if (c >= 0x0102 && c <= 0x01A0 && (c % 2 == 0)) return c + 1;   // Ă, Đ, Ĩ, Ũ, Ơ
    if (c >= 0x1EA0 && c <= 0x1EF8 && (c % 2 == 0)) return c + 1;   // Ạ..Ỹ (Latin Extended Additional)
    return c;
}

wchar_t TelexEngine::ToUpperViet(wchar_t c) {
    if (c >= L'a' && c <= L'z') return c - 32;
    if (c >= 0x00E0 && c <= 0x00FD && c != 0x00F7) return c - 0x20;
    if (c == 0x01B0) return 0x01AF; // ư -> Ư
    if (c >= 0x0103 && c <= 0x01A1 && (c % 2 != 0)) return c - 1;
    if (c >= 0x1EA1 && c <= 0x1EF9 && (c % 2 != 0)) return c - 1;
    return c;
}

// ---------------------------------------------------------------------------
// Constructor - Hàm khởi tạo
// ---------------------------------------------------------------------------
TelexEngine::TelexEngine() {
    _canRestore = false;
    _undoTextLen = 0;
    _undoEraseLen = 0;
    _prevTextLen = _prevRawLen = 0;
    _ctxTextLen = _ctxRawLen = 0;
    ResetState();
}

// ---------------------------------------------------------------------------
// ResetState – zero tất cả mà không chạm vào display.
// ---------------------------------------------------------------------------
void TelexEngine::ResetState() {
    _bufferCount = 0;
    _textLen     = 0;
    _toneIndex   = -1;
    _lastOutputLen = 0;
    _lastOutput[0] = L'\0';
    for (int i = 0; i < MAX_BUFFER; i++) {
        _buffer[i].raw    = 0;
        _buffer[i].output = 0;
        _text[i]          = 0;
    }
}

// ---------------------------------------------------------------------------
// ResetFull – discard buffer và invalidate recall state.
// ---------------------------------------------------------------------------
void TelexEngine::ResetFull() {
    ResetState();
    _canRestore = false;
    _undoEraseLen = 0;
    _prevTextLen = _prevRawLen = 0;
}

// ---------------------------------------------------------------------------
// SaveState – cache state từ hiện tại để recall.
// ---------------------------------------------------------------------------
void TelexEngine::SaveState() {
    if (_bufferCount > 0) {
        _savedBufferCount = _bufferCount;
        for (int i = 0; i < _bufferCount; i++) _savedBuffer[i] = _buffer[i];
        
        _savedTextLen = _textLen;
        for (int i = 0; i < _textLen; i++) _savedText[i] = _text[i];
        
        _savedToneIndex = _toneIndex;
        _canRestore = true;
    }
}

// ---------------------------------------------------------------------------
// CommitWord – lưu state để recall, sau đó reset.
// ---------------------------------------------------------------------------
void TelexEngine::CommitWord() {
    SaveState();
    ResetState();
}

// ---------------------------------------------------------------------------
// ReplayKey – Xử lý 1 phím thô: record vào _buffer, thử modifiers, fallback.
// Dùng chung cho OnKeyDown chính và Backspace replay.
// ---------------------------------------------------------------------------
void TelexEngine::ReplayKey(wchar_t ch) {
    wchar_t lo = ToLowerViet(ch);

    _buffer[_bufferCount].raw    = ch;
    _buffer[_bufferCount].output = ch;
    _bufferCount++;

    bool bypass = ShouldBypassWord() || HasCamelCase();
    bool appliedModifier = false;

    bool isDoubleKey = false;
    bool isHookKey = false;

    if (inputMethod == InputMethod::Telex) {
        isDoubleKey = (lo == L'a' || lo == L'e' || lo == L'o' || lo == L'd');
        isHookKey = (lo == L'w');
    } else if (inputMethod == InputMethod::VNI) {
        isDoubleKey = (lo == L'6' || lo == L'9');
        isHookKey = (lo == L'7' || lo == L'8');
    } else if (inputMethod == InputMethod::VIQR || inputMethod == InputMethod::VIQRStar) {
        isDoubleKey = (lo == L'^' || lo == L'd' || lo == L'D');
        if (inputMethod == InputMethod::VIQRStar) {
            isDoubleKey = isDoubleKey || (lo == L'*');
        }
        isHookKey = (lo == L'+' || lo == L'(');
    }

    if (!bypass && isDoubleKey) {
        if (_textLen > 0 && ApplyDoubleKeys(ch)) appliedModifier = true;
    }
    if (!bypass && !appliedModifier && isHookKey && _textLen > 0) {
        if (ApplyHookKeys(ch)) appliedModifier = true;
    }
    if (!bypass && !appliedModifier) {
        int ti = CayData::GetToneIndex(lo, inputMethod);
        if (ti >= 0 && _textLen > 0) {
            if (ApplyToneMarks(ti)) appliedModifier = true;
        }
    }
    if (!appliedModifier) {
        if (_textLen < MAX_BUFFER - 1) {
            _text[_textLen++] = ch;
            _text[_textLen]   = L'\0';
        }
    }

    // --- BÙ DẤU Ư CHO UƠ KHI CÓ PHỤ ÂM CUỐI ---
    if (!bypass && _textLen >= 3) {
        for (int i = 0; i < _textLen - 1; i++) {
            wchar_t v1 = ToLowerViet(CayData::StripTone(_text[i]));
            wchar_t v2 = ToLowerViet(CayData::StripTone(_text[i+1]));
            if (v1 == L'u' && v2 == L'\u01a1') { // uơ
                // Kiểm tra xem có phụ âm (hoặc ký tự bất kỳ không phải nguyên âm) sau ơ hay không
                bool hasAnyCharAfter = (i + 1 < _textLen - 1);
                if (hasAnyCharAfter) {
                    // Biến đổi u -> ư
                    bool isUpper = (_text[i] == ToUpperViet(_text[i]) && _text[i] != ToLowerViet(_text[i]));
                    wchar_t prevBase = CayData::StripTone(_text[i]);
                    int prevTone = 0;
                    for (int t = 1; t <= 5; t++) {
                        if (CayData::GetToneMark(prevBase, t) == _text[i] || 
                            CayData::GetToneMark(ToLowerViet(prevBase), t) == ToLowerViet(_text[i])) {
                            prevTone = t;
                            break;
                        }
                    }
                    wchar_t newPrevBase = isUpper ? L'\u01AF' : L'\u01b0'; // Ư/ư
                    _text[i] = prevTone ? CayData::GetToneMark(newPrevBase, prevTone) : newPrevBase;
                }
            }
        }
    }
}

void TelexEngine::UpdateScreen(const wchar_t* newOutput, int newOutputLen) {
    // 1. Kiểm tra xem có giống nhau không
    bool isIdentical = (_lastOutputLen == newOutputLen);
    if (isIdentical) {
        for (int i = 0; i < newOutputLen; i++) {
            if (_lastOutput[i] != newOutput[i]) {
                isIdentical = false;
                break;
            }
        }
    }
    if (isIdentical) return;

    // 2. Tìm prefix chung
    int commonPrefixLen = 0;
    int minLen = _lastOutputLen < newOutputLen ? _lastOutputLen : newOutputLen;
    for (int i = 0; i < minLen; i++) {
        if (_lastOutput[i] == newOutput[i]) {
            commonPrefixLen++;
        } else {
            break;
        }
    }

    // 3. Tính toán diff chính xác mà không có padding giả
    int backspacesNeeded = _lastOutputLen - commonPrefixLen;
    const wchar_t* textToType = newOutput + commonPrefixLen;
    int textToTypeLen = newOutputLen - commonPrefixLen;

    // 4. Inject phím chính xác
    if (backspacesNeeded > 0 || textToTypeLen > 0) {
        if (OnInjectText) OnInjectText(backspacesNeeded, textToType, textToTypeLen);
    }

    // 5. Update state
    for (int i = 0; i < newOutputLen; i++) {
        _lastOutput[i] = newOutput[i];
    }
    _lastOutput[newOutputLen] = L'\0';
    _lastOutputLen = newOutputLen;
}

// ---------------------------------------------------------------------------
// Commit – thay thế từ đang hiển thị bằng _text[0.._textLen).
// ---------------------------------------------------------------------------
void TelexEngine::Commit(int extraBs) {
    UpdateScreen(_text, _textLen);
}

// ---------------------------------------------------------------------------
// FallbackToRaw – revert về các ký tự ASCII thô user đã gõ.
// Được gọi khi engine quyết định input là tiếng Anh.
// ---------------------------------------------------------------------------
void TelexEngine::FallbackToRaw() {
    // Xây chuỗi ASCII thô từ _buffer.
    wchar_t raw[MAX_BUFFER];
    int rawLen = 0;
    for (int i = 0; i < _bufferCount && rawLen < MAX_BUFFER - 1; i++) {
        raw[rawLen++] = _buffer[i].raw;
    }
    raw[rawLen] = L'\0';

    // So với chữ đang thật sự trên màn hình (_lastOutput): có thể đã là chữ gốc nhờ nhận từ khi đang gõ.
    UpdateScreen(raw, rawLen);

    // Update _text để phản ánh fallback.
    for (int i = 0; i < rawLen; i++) _text[i] = raw[i];
    _text[rawLen] = L'\0';
    _textLen = rawLen;
    _toneIndex = -1;
    _canRestore = false;
}

// ---------------------------------------------------------------------------
// ApplyDictionary – từ điển gõ kỹ thuật.
// Tra cụm chữ cái ASCII cuối cùng của _buffer (phím gốc, không phân biệt hoa
// thường). Nếu có trong từ điển: phần đứng trước cụm đó được replay lại như
// bình thường (vd "tôi/"), còn cụm đó xuất ra đúng như đã gõ.
// ---------------------------------------------------------------------------
bool TelexEngine::ApplyDictionary() {
    if (!OnDictLookup || inputMethod != InputMethod::Telex) return false;

    int start = _bufferCount;
    while (start > 0 && IsAlpha(_buffer[start - 1].raw)) start--;
    int runLen = _bufferCount - start;
    if (runLen < 1) return false;

    wchar_t word[MAX_BUFFER];
    for (int i = 0; i < runLen; i++) word[i] = ToLowerViet(_buffer[start + i].raw);
    word[runLen] = L'\0';
    if (!OnDictLookup(word, runLen)) return false;

    // Lưu phím gốc và trạng thái màn hình (ResetState sẽ xoá cả hai).
    MyKey keys[MAX_BUFFER];
    int keyCount = _bufferCount;
    for (int i = 0; i < keyCount; i++) keys[i] = _buffer[i];

    wchar_t lastOutput[MAX_BUFFER];
    int lastOutputLen = _lastOutputLen;
    for (int i = 0; i < lastOutputLen; i++) lastOutput[i] = _lastOutput[i];

    ResetState();
    for (int i = 0; i < start; i++) ReplayKey(keys[i].raw);
    for (int i = start; i < keyCount && _textLen < MAX_BUFFER - 1; i++) {
        _text[_textLen++] = keys[i].raw;
    }
    _text[_textLen] = L'\0';

    for (int i = 0; i < keyCount; i++) _buffer[i] = keys[i];
    _bufferCount = keyCount;
    _toneIndex = -1;

    _lastOutputLen = lastOutputLen;
    for (int i = 0; i < lastOutputLen; i++) _lastOutput[i] = lastOutput[i];
    _lastOutput[_lastOutputLen] = L'\0';

    UpdateScreen(_text, _textLen);
    return true;
}

// ---------------------------------------------------------------------------
// Lọc thô tiếng Anh (dùng cho tính năng Auto Restore)
// ---------------------------------------------------------------------------
static bool IsLikelyEnglishWord(const wchar_t* text, int len) {
    if (len < 2) return false;

    bool hasVowel = false;
    int consonantCount = 0;

    for (int i = 0; i < len; i++) {
        wchar_t c = text[i];

        // Lọc ký tự cấm (nếu còn sót lại từ tiếng Việt như đ)
        if (c < L'a' || c > L'z') return false;

        bool isVowel = (c == L'a' || c == L'e' || c == L'i' || c == L'o' || c == L'u' || c == L'y');
        if (isVowel) {
            hasVowel = true;
            consonantCount = 0;
        } else {
            consonantCount++;
            if (consonantCount > 4) return false; // Lọc giới hạn phụ âm
        }

        // Lọc chữ đúp cấm kỵ trong tiếng Anh
        if (i < len - 1 && c == text[i + 1]) {
            if (c == L'q' || c == L'h' || c == L'j' || c == L'k' || c == L'x' || c == L'v' || c == L'w' || c == L'y') {
                return false;
            }
        }
    }

    return hasVowel;
}

// ---------------------------------------------------------------------------
// LEVEL 2: Validator cấu trúc — Kiểm tra âm tiết bằng cách walk pointer
// ---------------------------------------------------------------------------
// extraInitials: chấp nhận f, j, w, z làm phụ âm đầu (công tắc trong Cấu hình).
// strict: khắt khe như chính tả tiếng Việt thật (dùng khi từ đã kết thúc). Mặc định bảng nhân nguyên âm
// cho phép dạng chưa gõ đủ mũ/móc (ie, ue, uo...) vì từ còn đang được gõ dở.
static bool IsCompleteSyllable(const wchar_t* s, int len, bool extraInitials, bool strict = false) {
    if (len == 0 || len > 20) return false;

    // Bảng phụ âm đầu, sắp xếp: dài trước để tránh match ngắn hơn (đã có tiếng Việt)
    static const wchar_t* s_initials[] = {
        L"ngh", L"gh", L"gi", L"ng", L"nh", L"ph",
        L"qu", L"th", L"tr", L"ch", L"kh", L"\u0111", // đ
        L"b", L"c", L"d", L"g", L"h", L"k",
        L"l", L"m", L"n", L"p", L"r", L"s",
        L"t", L"v", L"x",
        L"f", L"j", L"w", L"z", // phụ âm đầu kiểu gõ hiện đại: zui zẻ, fải, jờ, wá
        L"" // empty string = không có phụ âm đầu
    };

    // Bảng nhân nguyên âm hợp lệ, dài trước (đã có tiếng Việt)
    static const wchar_t* s_nuclei[] = {
        // 3 nguyên âm
        L"i\u00eau", L"y\u00eau", L"\u01b0\u01a1u", L"u\u00f4i", L"\u01b0\u01a1i", L"oai", L"oay",
        L"uya", L"uy\u00ea", L"ieu", L"yeu", L"uoi", L"uou", L"oao", L"oeo", L"uyu", L"uye",
        L"uay",
        // 2 nguyên âm
        L"ai", L"ao", L"au", L"ay",
        L"\u00e2u", L"\u00e2y",
        L"eo", L"\u00eau", L"eu",
        L"ia", L"i\u00ea", L"ie",
        L"iu",
        L"oa", L"oai", L"o\u0103", L"oe", L"oi", L"oo",
        L"\u00f4i",
        L"\u01a1i",
        L"ua", L"u\u00e2", L"u\u00ea", L"ui", L"u\u00f4", L"uy", L"uo", L"ue", L"u\u01a1",
        L"\u01b0a", L"\u01b0i", L"\u01b0u", L"\u01b0\u01a1",
        L"ya", L"y\u00ea", L"ye", L"uu",
        // 1 nguyên âm
        L"a", L"\u0103", L"\u00e2",
        L"e", L"\u00ea",
        L"i",
        L"o", L"\u00f4", L"\u01a1",
        L"u", L"\u01b0",
        L"y",
    };

    // Bảng phụ âm cuối hợp lệ, dài trước (đã có tiếng Việt)
    static const wchar_t* s_finals[] = {
        L"ng", L"nh", L"ch",
        L"c", L"m", L"n", L"p", L"t",
        L""  // không có phụ âm cuối
    };

    const wchar_t* pos = s;
    const wchar_t* end = s + len;

    auto matchStr = [&](const wchar_t* pattern, int plen) -> bool {
        if (pos + plen > end) return false;
        for (int i = 0; i < plen; i++) {
            if (pos[i] != pattern[i]) return false;
        }
        return true;
    };

    // ── BLOCK 1: Khớp phụ âm đầu ────────────────────────────── (đã có tiếng Việt)
    const wchar_t* matchedInitial = nullptr;
    for (int i = 0; i < (int)(sizeof(s_initials)/sizeof(s_initials[0])); i++) {
        int ilen = CayStrLen(s_initials[i]);
        if (ilen == 0) { matchedInitial = L""; break; }
        wchar_t c0 = s_initials[i][0];
        if (!extraInitials && ilen == 1 && (c0 == L'f' || c0 == L'j' || c0 == L'w' || c0 == L'z')) continue;
        if (matchStr(s_initials[i], ilen)) {
            pos += ilen;
            matchedInitial = s_initials[i];
            break;
        }
    }

    // Special case cho "gi": nếu phần còn lại KHÔNG bắt đầu bằng nguyên âm
    // (ví dụ "gì", "gìn", "gíp"), có nghĩa là 'i' thực sự là nhân nguyên âm.
    if (matchedInitial && matchedInitial[0] == L'g' && matchedInitial[1] == L'i' && matchedInitial[2] == L'\0') {
        if (pos == end || !CayData::IsVowel(CayData::StripTone(*pos))) {
            pos--; // Roll back 1 character để 'i' trở thành nhân nguyên âm
        }
    }
    if (!matchedInitial) return false;

    // ── BLOCK 2: Khớp nhân nguyên âm (bắt buộc) ─────────────── (đã có tiếng Việt)
    const wchar_t* matchedNucleus = nullptr;
    for (int i = 0; i < (int)(sizeof(s_nuclei)/sizeof(s_nuclei[0])); i++) {
        int nlen = CayStrLen(s_nuclei[i]);
        if (matchStr(s_nuclei[i], nlen)) {
            pos += nlen;
            matchedNucleus = s_nuclei[i];
            break;
        }
    }
    if (!matchedNucleus) return false;

    // ── BLOCK 3: Khớp phụ âm cuối (tùy chọn) ───────────────── (đã có tiếng Việt)
    const wchar_t* matchedFinal = nullptr;
    for (int i = 0; i < (int)(sizeof(s_finals)/sizeof(s_finals[0])); i++) {
        int flen = CayStrLen(s_finals[i]);
        if (flen == 0) {
            matchedFinal = L""; 
            break;
        }
        if (matchStr(s_finals[i], flen)) {
            pos += flen;
            matchedFinal = s_finals[i];
            break;
        }
    }

    // ── CẢI TIẾN 2: LOGIC NUCLEUS + FINAL (Nucleus-Final Pairing Rule) ──
    if (matchedNucleus && matchedFinal && matchedFinal[0] != L'\0') {
        auto isStrEqual = [](const wchar_t* s1, const wchar_t* s2) {
            while (*s1 && *s2) {
                if (*s1 != *s2) return false;
                s1++; s2++;
            }
            return (*s1 == *s2);
        };

        // Quy tắc 1: nh, ch CHỈ đi với a, i, ê, y, oa, uy, uê
        if (isStrEqual(matchedFinal, L"nh") || isStrEqual(matchedFinal, L"ch")) {
            bool valid = isStrEqual(matchedNucleus, L"a") ||
                         isStrEqual(matchedNucleus, L"i") ||
                         isStrEqual(matchedNucleus, L"\u00ea") || // ê
                         isStrEqual(matchedNucleus, L"y") ||
                         isStrEqual(matchedNucleus, L"oa") ||
                         isStrEqual(matchedNucleus, L"uy") ||
                         isStrEqual(matchedNucleus, L"u\u00ea");  // uê
            if (!valid) return false;
        }

        // Quy tắc 2: ng, c KHÔNG đi với i, ê, y (không có ing, ic, êng, êc)
        // Lưu ý: iê, yê, uô, ươ đi với ng/c bình thường
        if (isStrEqual(matchedFinal, L"ng") || isStrEqual(matchedFinal, L"c")) {
            bool invalid = isStrEqual(matchedNucleus, L"i") ||
                           isStrEqual(matchedNucleus, L"\u00ea") || // ê
                           isStrEqual(matchedNucleus, L"y");
            if (invalid) return false;
        }
    }

    // ── CHẾ ĐỘ KHẮT KHE: luật chính tả tiếng Việt thật, chỉ dùng khi từ đã kết thúc ──
    if (strict && matchedNucleus) {
        auto eq = [](const wchar_t* a, const wchar_t* b) {
            while (*a && *a == *b) { a++; b++; }
            return *a == *b;
        };
        auto inList = [&](const wchar_t* const* list, int n, const wchar_t* w) {
            for (int i = 0; i < n; i++) if (eq(list[i], w)) return true;
            return false;
        };
        const bool hasFinal = matchedFinal && matchedFinal[0] != L'\0';

        // Nhân còn thiếu mũ/móc/trăng: tiếng Việt thật phải là iê, uê, uô, ươ, yê, êu...
        static const wchar_t* const kPlain[] = { L"ue", L"ie", L"ye", L"uo", L"uye", L"ieu", L"yeu", L"uoi", L"uou", L"eu", L"uu" };
        if (inList(kPlain, (int)(sizeof(kPlain)/sizeof(kPlain[0])), matchedNucleus)) return false;

        // Nguyên âm đôi/ba kết thúc bằng bán nguyên âm, hoặc ia/ua/ưa, không có phụ âm cuối.
        static const wchar_t* const kOpenOnly[] = {
            L"ai", L"ao", L"au", L"ay", L"\u00e2u", L"\u00e2y", L"eo", L"\u00eau", L"iu", L"oi", L"\u00f4i", L"\u01a1i",
            L"ui", L"\u01b0i", L"\u01b0u", L"oai", L"oay", L"uay", L"i\u00eau", L"y\u00eau", L"u\u00f4i", L"\u01b0\u01a1i",
            L"\u01b0\u01a1u", L"oao", L"oeo", L"uyu", L"ia", L"ya", L"ua", L"\u01b0a" };
        if (hasFinal && inList(kOpenOnly, (int)(sizeof(kOpenOnly)/sizeof(kOpenOnly[0])), matchedNucleus)) return false;

        // ă và â không đứng một mình.
        if (!hasFinal && (eq(matchedNucleus, L"\u0103") || eq(matchedNucleus, L"\u00e2"))) return false;

        // c/k, g/gh, ng/ngh đi với nguyên âm đúng loại (e, ê, i, y là nguyên âm trước).
        wchar_t v0 = matchedNucleus[0];
        bool front = (v0 == L'e' || v0 == L'\u00ea' || v0 == L'i' || v0 == L'y');
        if (matchedInitial) {
            if (eq(matchedInitial, L"c") && front) return false;
            if (eq(matchedInitial, L"k") && !front) return false;
            if (eq(matchedInitial, L"gh") && !front) return false;
            if (eq(matchedInitial, L"g") && front) return false;
            if (eq(matchedInitial, L"ngh") && !front) return false;
            if (eq(matchedInitial, L"ng") && front) return false;
        }
    }

    // (Đã gỡ bỏ BLOCK 4 khớp tail do s_nuclei đã bao quát toàn bộ)

    // ── KIỂM TRA KẾT THÚC ── (đã có tiếng Việt)
    return (pos == end);
}

// ---------------------------------------------------------------------------
// ShouldBypassWord
//
// Trả về true nếu sequence hiện tại trông giống tiếng Anh và nên bypass
// transform tiếng Việt.
// ---------------------------------------------------------------------------
bool TelexEngine::HasCamelCase() const {
    bool seenLower = false;
    for (int i = 0; i < _bufferCount; i++) {
        wchar_t c = _buffer[i].raw;
        if (c >= L'a' && c <= L'z') seenLower = true;
        else if (c >= L'A' && c <= L'Z' && seenLower) return true;
    }
    return false;
}

bool TelexEngine::IsImpossibleSyllable() const {
    if (inputMethod != InputMethod::Telex) return false;
    // dd đầu từ (đôla, đag): tiếng Anh không có, người gõ đang gõ chữ Việt viết liền.
    if (_bufferCount >= 2 && ToLowerViet(_buffer[0].raw) == L'd' && ToLowerViet(_buffer[1].raw) == L'd') return false;
    bool seenVowel = false;
    wchar_t fin0 = 0;
    int finLen = 0;
    for (int i = 0; i < _bufferCount; i++) {
        wchar_t c = ToLowerViet(_buffer[i].raw);
        if (c < L'a' || c > L'z') return false;
        bool v = (c == L'a' || c == L'e' || c == L'i' || c == L'o' || c == L'u' || c == L'y');
        if (!seenVowel) { seenVowel = v; continue; }
        if (c == L's' || c == L'f' || c == L'r' || c == L'x' || c == L'j' || c == L'z' || c == L'w') continue;
        if (v) { if (finLen > 0) return true; continue; }   // nguyên âm sau phụ âm cuối: đã sang âm tiết thứ hai
        if (finLen == 0) {
            if (c != L'c' && c != L'm' && c != L'n' && c != L'p' && c != L't') return true;
            fin0 = c;
        } else if (finLen == 1) {
            if (!((fin0 == L'c' && c == L'h') || (fin0 == L'n' && (c == L'g' || c == L'h')))) return true;
        } else {
            return true;
        }
        finLen++;
    }
    return false;
}

bool TelexEngine::ShouldBypassWord() const {
    if (_bufferCount == 0) return false;
    if (IsImpossibleSyllable()) return true;

    // Trích xuất các phím gốc đã gõ (chuyển về chữ thường để dễ check)
    wchar_t raw[16] = {0};
    int len = _bufferCount < 15 ? _bufferCount : 15;
    for(int i = 0; i < len; i++) {
        raw[i] = ToLowerViet(_buffer[i].raw);
    }

    // ── CẢI TIẾN 1: Strict Tone-Final Consonant Rule ──
    // Đưa lên đầu để bắt ngay các ngoại lệ dù đã có dấu tiếng Việt trước đó
    if (_textLen >= 1) {
        wchar_t textLo[MAX_BUFFER];
        for (int i = 0; i < _textLen; i++) {
            textLo[i] = ToLowerViet(CayData::StripTone(_text[i]));
        }
        textLo[_textLen] = L'\0';

        wchar_t lastC = textLo[_textLen - 1];
        bool endsWithPtkc = false;
        
        // Kiểm tra kết thúc bằng c, p, t hoặc ch
        if (lastC == L'c' || lastC == L'p' || lastC == L't') {
            endsWithPtkc = true;
        } else if (_textLen >= 2 && textLo[_textLen - 2] == L'c' && textLo[_textLen - 1] == L'h') {
            endsWithPtkc = true;
        }
        
        if (endsWithPtkc) {
            // Âm tiết kết thúc bằng c, ch, p, t đang mang dấu Huyền(1), Hỏi(3), Ngã(4)
            if (_toneIndex == 1 || _toneIndex == 3 || _toneIndex == 4) return true;
            
            // Hoặc phím vừa gõ chuẩn bị tạo ra dấu Huyền(f), Hỏi(r), Ngã(x)
            if (len > 0) {
                wchar_t lastKey = raw[len - 1];
                if (lastKey == L'f' || lastKey == L'r' || lastKey == L'x') return true;
            }
        }
    }

    // Bỏ qua nếu đã có dấu tiếng Việt hợp lệ
    if (CayData::HasVietnameseMark(_text, _textLen)) return false;

    // LEVEL 1: Hard Filter — f, j, w, z ở đầu từ là tiếng Anh, trừ khi người dùng bật
    // kiểu gõ dùng chúng làm phụ âm đầu ("zui zẻ", "fải", "jờ").
    if (!allowExtraInitials && (raw[0] == L'w' || raw[0] == L'f' || raw[0] == L'j' || raw[0] == L'z')) return true;

    if (len >= 2) {
        // Lu?t Q: B?t bu?c di v?i u
        if (raw[0] == L'q' && raw[1] != L'u') return true;
        
        // Lu?t P: B?t bu?c di v?i h (B? qua c�c t? mu?n nhu pin, pa-t� d? t?i uu g� public, padding)
        if (raw[0] == L'p' && raw[1] != L'h') return true;

        // Lu?t Ph? �m k�p: Ti?ng Vi?t ch? c� 8 c?p ph? �m k�p h?p l? ? d?u t?.
        // Helper: Ki?m tra xem k� t? c� ph?i l� ph? �m ASCII kh�ng
        auto isConsonant = [](wchar_t c) {
            return (c >= L'a' && c <= L'z') && 
                   (c != L'a' && c != L'e' && c != L'i' && c != L'o' && c != L'u' && c != L'y');
        };

        if (isConsonant(raw[0]) && isConsonant(raw[1])) {
            bool validVietCluster = 
                (raw[0] == L'c' && raw[1] == L'h') ||
                (raw[0] == L'g' && raw[1] == L'h') ||
                (raw[0] == L'k' && raw[1] == L'h') ||
                (raw[0] == L'n' && (raw[1] == L'g' || raw[1] == L'h')) ||
                (raw[0] == L'p' && raw[1] == L'h') ||
                (raw[0] == L't' && (raw[1] == L'h' || raw[1] == L'r')) ||
                (raw[0] == L'd' && raw[1] == L'd'); // <--- B? SUNG NGO?I L? CHO CH? "�" T?I ��Y
            
            // N?u l� 2 ph? �m d?ng d?u nhung kh�ng n?m trong danh s�ch tr�n -> 100% English (vd: class, style, block)
            if (!validVietCluster) return true;
        }
        if (raw[0] == L'c' && (raw[1] == L'i' || raw[1] == L'e' || raw[1] == L'\u00EA' || raw[1] == L'y')) return true;
        if (raw[0] == L'k' && !(raw[1] == L'h' || raw[1] == L'i' || raw[1] == L'e' || raw[1] == L'\u00EA' || raw[1] == L'y')) return true;
        if (raw[0] == L'g' && (raw[1] == L'e' || raw[1] == L'\u00EA' || raw[1] == L'y')) return true;
        if (len >= 3 && raw[0] == L'g' && raw[1] == L'h') {
            if (raw[2] != L'i' && raw[2] != L'e' && raw[2] != L'\u00EA' && raw[2] != L'y') return true;
        }
        if (len >= 3 && raw[0] == L'n' && raw[1] == L'g' && raw[2] != L'h') {
            if (raw[2] == L'i' || raw[2] == L'e' || raw[2] == L'\u00EA' || raw[2] == L'y') return true;
        }
        if (len >= 4 && raw[0] == L'n' && raw[1] == L'g' && raw[2] == L'h') {
            if (raw[3] != L'i' && raw[3] != L'e' && raw[3] != L'\u00EA' && raw[3] != L'y') return true;
        }
    }

    // ── CẢI TIẾN: Multiple Syllables Rule (V -> C+ -> V) ──
    // Giúp detect ngay khi user gõ lố sang âm tiết thứ 2 mà không có dấu cách (vd: banhang)
    bool foundVowel = false;
    bool foundConsonantAfterVowel = false;
    for (int i = 0; i < len; i++) {
        wchar_t c = raw[i];
        bool isV = (c == L'a' || c == L'e' || c == L'i' || c == L'o' || c == L'u' || c == L'y');
        bool isC = (c >= L'a' && c <= L'z' && !isV);
        if (isV) {
            if (foundConsonantAfterVowel) {
                // Đã thấy V -> C -> V
                // Ngoại lệ: 'qu', 'gi' được tính là phụ âm đầu nên không dính lỗi này nếu C trước đó thuộc về phụ âm đầu
                // Nhưng vì chúng ta duyệt raw từ trái qua phải, nếu là "qu" thì q(C), u(V), a(V). Không bị VCV.
                // Cho nên logic này an toàn và đúng đắn.
                return true; 
            }
            foundVowel = true;
        } else if (isC) {
            if (foundVowel) {
                // Nếu ký tự này là w (dấu móc) hoặc s/f/r/x/j (dấu thanh) thì sao?
                // Trong raw, nó vẫn tính là C. Nhưng nếu sau đó có V thì chắc chắn là sai.
                // (VD: o w a -> ow là ơ, a là a -> ơa -> VCV -> sai)
                foundConsonantAfterVowel = true;
            }
        }
    }

    // LEVEL 2: Structural Validator
    bool hasVowel = false;
    for (int i = 0; i < _textLen; i++) {
        if (CayData::IsVowel(_text[i])) { hasVowel = true; break; }
    }
    
    if (hasVowel) {
        wchar_t textLo[MAX_BUFFER];
        for (int i = 0; i < _textLen; i++) {
            textLo[i] = ToLowerViet(CayData::StripTone(_text[i]));
        }
        textLo[_textLen] = L'\0';
        
        if (!IsCompleteSyllable(textLo, _textLen, allowExtraInitials)) return true;
    } else {
        if (_textLen >= 5) return true;
    }

    return false;
}

// ---------------------------------------------------------------------------
// FindTonePosition
//
// Returns the index in _text[] where the tone mark should be placed.
// ---------------------------------------------------------------------------
int TelexEngine::FindTonePosition() const {
    if (_textLen == 0) return -1;

    // Collect vowel positions.
    int first = -1, last = -1, count = 0;
    for (int i = 0; i < _textLen; i++) {
        if (CayData::IsVowel(_text[i])) {
            if (first == -1) first = i;
            last = i;
            count++;
        }
    }
    if (count == 0) return -1;
    if (count == 1) return first;

    // Does a consonant follow the last vowel?
    bool hasConsonantFinal = false;
    for (int i = last + 1; i < _textLen; i++) {
        if (IsAlpha(_text[i]) && !CayData::IsVowel(_text[i])) {
            hasConsonantFinal = true;
            break;
        }
    }

    // Helper: get plain ASCII base of a potentially toned/hooked vowel.
    auto baseVowel = [](wchar_t c) -> wchar_t {
        return ToLowerViet(CayData::StripAccent(CayData::StripTone(c)));
    };

    if (count == 2) {
        if (hasConsonantFinal) return last; // e.g. "tuấn", "điện"

        // Nguyên âm thứ hai có mũ/móc/trăng (â, ê, ô, ơ, ă) nhận dấu, kể cả khi chưa gõ
        // phụ âm cuối: gõ dấu trước ("thuaajt", "tuaafn") vẫn ra "thuật", "tuần".
        wchar_t second = ToLowerViet(CayData::StripTone(_text[last]));
        if (CayData::StripAccent(second) != second) return last;

        wchar_t v1 = baseVowel(_text[first]);
        wchar_t v2 = baseVowel(_text[last]);

        // oa, oe
        if (v1 == L'o' && (v2 == L'a' || v2 == L'e')) return last;
        // uê, uy, uơ
        if (v1 == L'u' && (v2 == L'e' || v2 == L'y' || v2 == L'o')) return last;
        // iê
        if (v1 == L'i' && v2 == L'e') return last;

        // qu + vowel (e.g. quá)
        if (v1 == L'u' && first > 0 && ToLowerViet(_text[first - 1]) == L'q') return last;
        // gi + vowel (e.g. già)
        if (v1 == L'i' && first > 0 && ToLowerViet(_text[first - 1]) == L'g') return last;

        // Default for open 2-vowel syllable: first vowel (e.g. rồi, mèo, đôi, bơi, múa)
        return first;
    }

    if (count >= 3) {
        if (hasConsonantFinal) return last; // e.g. "tuyến", "giường"

        wchar_t v1 = baseVowel(_text[first]);
        wchar_t v2 = baseVowel(_text[first + 1]);
        wchar_t v3 = baseVowel(_text[last]);

        // uyê (incomplete "nguyễ", "chuyế") -> tone on ê
        if (v1 == L'u' && v2 == L'y' && v3 == L'e') return last;
        // giuô, giươ (incomplete "giuộ", "giượ") -> tone on ô/ơ
        if (v1 == L'i' && v2 == L'u' && v3 == L'o') return last;

        // Default 3-vowel: middle vowel (e.g. người, ngoài, khuya)
        return first + 1;
    }

    return last;
}


// ---------------------------------------------------------------------------
// StripAllTones – rewrite _text[] removing any tone mark from every vowel.
// ---------------------------------------------------------------------------
void TelexEngine::StripAllTones() {
    for (int i = 0; i < _textLen; i++) {
        wchar_t stripped = CayData::StripTone(_text[i]);
        _text[i] = stripped;
    }
}

bool TelexEngine::ApplyDoubleKeys(wchar_t key) {
    wchar_t originalLoKey = ToLowerViet(key);

    for (int j = _textLen - 1; j >= 0; j--) {
        wchar_t target = _text[j];
        wchar_t baseTarget = CayData::StripTone(target);
        wchar_t loBase = ToLowerViet(baseTarget);
        bool isUpper = (ToLowerViet(target) != target) || (target >= L'A' && target <= L'Z');

        wchar_t loKey = originalLoKey;
        if (inputMethod == InputMethod::VNI) {
            if (loKey == L'6' && (loBase == L'a' || loBase == L'\u00e2' || loBase == L'\u0103')) loKey = L'a';
            else if (loKey == L'6' && (loBase == L'e' || loBase == L'\u00ea')) loKey = L'e';
            else if (loKey == L'6' && (loBase == L'o' || loBase == L'\u00f4' || loBase == L'\u01a1')) loKey = L'o';
            else if (loKey == L'9' && (loBase == L'd' || loBase == L'\u0111')) loKey = L'd';
        } else if (inputMethod == InputMethod::VIQR || inputMethod == InputMethod::VIQRStar) {
            if ((loKey == L'^' || loKey == L'*') && (loBase == L'a' || loBase == L'\u00e2' || loBase == L'\u0103')) loKey = L'a';
            else if ((loKey == L'^' || loKey == L'*') && (loBase == L'e' || loBase == L'\u00ea')) loKey = L'e';
            else if ((loKey == L'^' || loKey == L'*') && (loBase == L'o' || loBase == L'\u00f4' || loBase == L'\u01a1')) loKey = L'o';
            else if ((loKey == L'd' || loKey == L'D') && (loBase == L'd' || loBase == L'\u0111')) loKey = L'd';
        }

        if (loKey != L'a' && loKey != L'e' && loKey != L'o' && loKey != L'd') {
            if (!CayData::IsVowel(loBase) && loBase != L'd' && loBase != L'\u0111') {
                continue;
            }
            continue;
        }

        int tone = 0;
        for (int t = 1; t <= 5; t++) {
            if (CayData::GetToneMark(baseTarget, t) == target || CayData::GetToneMark(ToLowerViet(baseTarget), t) == ToLowerViet(target)) {
                tone = t; break;
            }
        }

        // 1. Undo logic
        if (loKey == L'a' && (loBase == L'\u00e2' || loBase == L'\u0103')) {
            wchar_t newBase = isUpper ? L'A' : L'a';
            _text[j] = tone ? CayData::GetToneMark(newBase, tone) : newBase;
            if (_textLen < MAX_BUFFER - 1) { _text[_textLen++] = key; _text[_textLen] = L'\0'; }
 return true;
        }
        if (loKey == L'e' && loBase == L'\u00ea') {
            wchar_t newBase = isUpper ? L'E' : L'e';
            _text[j] = tone ? CayData::GetToneMark(newBase, tone) : newBase;
            if (_textLen < MAX_BUFFER - 1) { _text[_textLen++] = key; _text[_textLen] = L'\0'; }
 return true;
        }
        if (loKey == L'o' && (loBase == L'\u00f4' || loBase == L'\u01a1')) {
            wchar_t newBase = isUpper ? L'O' : L'o';
            _text[j] = tone ? CayData::GetToneMark(newBase, tone) : newBase;
            if (_textLen < MAX_BUFFER - 1) { _text[_textLen++] = key; _text[_textLen] = L'\0'; }
 return true;
        }
        if (loKey == L'd' && loBase == L'\u0111') {
            wchar_t newBase = isUpper ? L'D' : L'd';
            _text[j] = tone ? CayData::GetToneMark(newBase, tone) : newBase;
            if (_textLen < MAX_BUFFER - 1) { _text[_textLen++] = key; _text[_textLen] = L'\0'; }
 return true;
        }

        // 2. Apply logic
        if (_toneIndex > 0 && tone == 0 && loBase != L'd' && loBase != L'\u0111') {
            continue;
        }

        if (loKey == L'a' && loBase == L'a') {
            wchar_t newBase = isUpper ? L'\u00C2' : L'\u00E2';
            _text[j] = tone ? CayData::GetToneMark(newBase, tone) : newBase;
 return true;
        }
        if (loKey == L'e' && loBase == L'e') {
            wchar_t newBase = isUpper ? L'\u00CA' : L'\u00EA';
            _text[j] = tone ? CayData::GetToneMark(newBase, tone) : newBase;
 return true;
        }
        if (loKey == L'o' && loBase == L'o') {
            wchar_t newBase = isUpper ? L'\u00D4' : L'\u00F4';
            _text[j] = tone ? CayData::GetToneMark(newBase, tone) : newBase;
 return true;
        }
        if (loKey == L'd' && loBase == L'd') {
            wchar_t newBase = isUpper ? L'\u0110' : L'\u0111';
            _text[j] = tone ? CayData::GetToneMark(newBase, tone) : newBase;
 return true;
        }
        
        if (!CayData::IsVowel(loBase) && loBase != L'd' && loBase != L'\u0111') {
            continue; // Bỏ dấu tại mọi nơi: keep searching backward even if we hit a consonant
        }
    }
    return false;
}

bool TelexEngine::ApplyHookKeys(wchar_t key) {
    wchar_t originalLoKey = ToLowerViet(key);

    for (int j = _textLen - 1; j >= 0; j--) {
        wchar_t target = _text[j];
        wchar_t baseTarget = CayData::StripTone(target);
        wchar_t loBase = ToLowerViet(baseTarget);
        bool isUpper = (ToLowerViet(target) != target) || (target >= L'A' && target <= L'Z');

        wchar_t loKey = originalLoKey;
        if (inputMethod == InputMethod::VNI) {
            if (loKey == L'8' && (loBase == L'a' || loBase == L'\u0103' || loBase == L'\u00e2')) loKey = L'w';
            else if (loKey == L'7' && (loBase == L'o' || loBase == L'\u01a1' || loBase == L'\u00f4')) loKey = L'w';
            else if (loKey == L'8' && (loBase == L'u' || loBase == L'\u01b0')) loKey = L'w';
        } else if (inputMethod == InputMethod::VIQR || inputMethod == InputMethod::VIQRStar) {
            if (loKey == L'(' && (loBase == L'a' || loBase == L'\u0103' || loBase == L'\u00e2')) loKey = L'w';
            else if (loKey == L'+' && (loBase == L'o' || loBase == L'\u01a1' || loBase == L'\u00f4')) loKey = L'w';
            else if (loKey == L'+' && (loBase == L'u' || loBase == L'\u01b0')) loKey = L'w';
        }

        if (loKey != L'w') {
            if (!CayData::IsVowel(loBase) && loBase != L'd' && loBase != L'\u0111') {
                continue;
            }
            continue;
        }

        int tone = 0;
        for (int t = 1; t <= 5; t++) {
            if (CayData::GetToneMark(baseTarget, t) == target || CayData::GetToneMark(ToLowerViet(baseTarget), t) == ToLowerViet(target)) {
                tone = t; break;
            }
        }

        // 1. Undo logic
        if (loBase == L'\u0103' || loBase == L'\u01a1' || loBase == L'\u01b0') {
            if (loBase == L'\u01a1' && j > 0 && ToLowerViet(CayData::StripTone(_text[j-1])) == L'\u01b0') {
                wchar_t prevBase = CayData::StripTone(_text[j-1]);
                bool prevUpper = (ToLowerViet(prevBase) != prevBase) || (prevBase >= L'A' && prevBase <= L'Z');
                int prevTone = 0;
                for (int t = 1; t <= 5; t++) {
                    if (CayData::GetToneMark(prevBase, t) == _text[j-1] || CayData::GetToneMark(ToLowerViet(prevBase), t) == ToLowerViet(_text[j-1])) {
                        prevTone = t; break;
                    }
                }
                wchar_t newPrevBase = prevUpper ? L'U' : L'u';
                wchar_t newCurrBase = isUpper ? L'O' : L'o';
                _text[j-1] = prevTone ? CayData::GetToneMark(newPrevBase, prevTone) : newPrevBase;
                _text[j]   = tone ? CayData::GetToneMark(newCurrBase, tone) : newCurrBase;
            } else {
                wchar_t newBase = (loBase == L'\u0103') ? (isUpper ? L'A' : L'a') :
                                  (loBase == L'\u01a1') ? (isUpper ? L'O' : L'o') : (isUpper ? L'U' : L'u');
                _text[j] = tone ? CayData::GetToneMark(newBase, tone) : newBase;
            }
            if (_textLen < MAX_BUFFER - 1) { _text[_textLen++] = key; _text[_textLen] = L'\0'; }
 return true;
        }
        if (loBase == L'u' && j > 0 && ToLowerViet(CayData::StripTone(_text[j-1])) == L'\u01b0') {
            wchar_t prevBase = CayData::StripTone(_text[j-1]);
            bool prevUpper = (ToLowerViet(prevBase) != prevBase) || (prevBase >= L'A' && prevBase <= L'Z');
            int prevTone = 0;
            for (int t = 1; t <= 5; t++) {
                if (CayData::GetToneMark(prevBase, t) == _text[j-1] || CayData::GetToneMark(ToLowerViet(prevBase), t) == ToLowerViet(_text[j-1])) {
                    prevTone = t; break;
                }
            }
            wchar_t newPrevBase = prevUpper ? L'U' : L'u';
            _text[j-1] = prevTone ? CayData::GetToneMark(newPrevBase, prevTone) : newPrevBase;
            if (_textLen < MAX_BUFFER - 1) { _text[_textLen++] = key; _text[_textLen] = L'\0'; }
            return true;
        }

        // 2. Apply logic
        if ((loBase == L'o' || loBase == L'\u01a1') && j > 0 && (ToLowerViet(CayData::StripTone(_text[j-1])) == L'u' || ToLowerViet(CayData::StripTone(_text[j-1])) == L'\u01b0')) {
            
            // Kiểm tra điều kiện uơ (th, h, q, kh và không có phụ âm cuối)
            bool isUoException = false;
            bool hasAnyCharAfter = (j < _textLen - 1);
            if (!hasAnyCharAfter) {
                int uIndex = j - 1;
                if (uIndex > 0) {
                    wchar_t p1 = ToLowerViet(CayData::StripTone(_text[uIndex - 1]));
                    if (p1 == L'h') {
                        isUoException = true;
                        if (uIndex > 1) {
                            wchar_t p2 = ToLowerViet(CayData::StripTone(_text[uIndex - 2]));
                            if (p2 == L't' || p2 == L'k') {
                                isUoException = true; // th, kh
                            } else if (p2 >= L'a' && p2 <= L'z') {
                                isUoException = false; // ch, ph, nh, gh...
                            }
                        }
                    } else if (p1 == L'q') {
                        isUoException = true; // q
                    }
                }
            }

            wchar_t prevBase = CayData::StripTone(_text[j-1]);
            bool prevUpper = (ToLowerViet(prevBase) != prevBase) || (prevBase >= L'A' && prevBase <= L'Z');
            int prevTone = 0;
            for (int t = 1; t <= 5; t++) {
                if (CayData::GetToneMark(prevBase, t) == _text[j-1] || CayData::GetToneMark(ToLowerViet(prevBase), t) == ToLowerViet(_text[j-1])) {
                    prevTone = t; break;
                }
            }

            if (isUoException) {
                // w chỉ bỏ dấu ơ thôi
                wchar_t newPrevBase = prevUpper ? L'U' : L'u'; // U/u
                wchar_t newCurrBase = isUpper ? L'\u01A0' : L'\u01a1'; // Ơ/ơ
                _text[j-1] = prevTone ? CayData::GetToneMark(newPrevBase, prevTone) : newPrevBase;
                _text[j]   = tone ? CayData::GetToneMark(newCurrBase, tone) : newCurrBase;
                return true;
            } else {
                // ngoài quy tắt bỏ thêm dấu thêm ư
                wchar_t newPrevBase = prevUpper ? L'\u01AF' : L'\u01b0'; // Ư/ư
                wchar_t newCurrBase = isUpper ? L'\u01A0' : L'\u01a1'; // Ơ/ơ
                _text[j-1] = prevTone ? CayData::GetToneMark(newPrevBase, prevTone) : newPrevBase;
                _text[j]   = tone ? CayData::GetToneMark(newCurrBase, tone) : newCurrBase;
                return true;
            }
        }
        
        if (loBase == L'a' && j > 0 && ToLowerViet(CayData::StripTone(_text[j-1])) == L'u') {
            // NẾU LÀ "QUA", BỎ QUA LOGIC BIẾN U->Ư
            bool isQu = (j >= 2 && ToLowerViet(_text[j-2]) == L'q');
            if (!isQu) {
                wchar_t prevBase = CayData::StripTone(_text[j-1]);
                bool prevUpper = (ToLowerViet(prevBase) != prevBase) || (prevBase >= L'A' && prevBase <= L'Z');
                int prevTone = 0;
                for (int t = 1; t <= 5; t++) {
                    if (CayData::GetToneMark(prevBase, t) == _text[j-1] || CayData::GetToneMark(ToLowerViet(prevBase), t) == ToLowerViet(_text[j-1])) {
                        prevTone = t; break;
                    }
                }
                wchar_t newPrevBase = prevUpper ? L'\u01AF' : L'\u01b0'; // Ư/ư
                _text[j-1] = prevTone ? CayData::GetToneMark(newPrevBase, prevTone) : newPrevBase;
                return true;
            }
        }
        if (loBase == L'u' && j > 0 && ToLowerViet(CayData::StripTone(_text[j-1])) == L'u') {
            wchar_t prevBase = CayData::StripTone(_text[j-1]);
            bool prevUpper = (ToLowerViet(prevBase) != prevBase) || (prevBase >= L'A' && prevBase <= L'Z');
            int prevTone = 0;
            for (int t = 1; t <= 5; t++) {
                if (CayData::GetToneMark(prevBase, t) == _text[j-1] || CayData::GetToneMark(ToLowerViet(prevBase), t) == ToLowerViet(_text[j-1])) {
                    prevTone = t; break;
                }
            }
            wchar_t newPrevBase = prevUpper ? L'\u01AF' : L'\u01b0'; // Ư/ư
            _text[j-1] = prevTone ? CayData::GetToneMark(newPrevBase, prevTone) : newPrevBase;
            return true;
        }
        
        // Cải tiến: Nếu chữ 'u' đứng cuối nhưng trước nó là 1 nguyên âm khác (vd: ou, au, eu, iu)
        // Thì không bao giờ nó nhận hook 'w' để thành 'ư' (trừ trường hợp 'uu' đã bắt ở trên).
        // Bỏ qua để vòng lặp lùi lại xử lý nguyên âm đứng trước (nhờ đó 'huou' + 'w' -> 'hươu')
        if (loBase == L'u' && j > 0) {
            wchar_t prevBase = ToLowerViet(CayData::StripTone(_text[j-1]));
            bool isGi = (prevBase == L'i' && j > 1 && ToLowerViet(CayData::StripTone(_text[j-2])) == L'g');
            if (!isGi && (CayData::IsVowel(prevBase) || prevBase == L'q')) {
                continue;
            }
        }

        wchar_t hookRule = CayData::GetHookRule(baseTarget);
        if (hookRule != L'\0') {
            _text[j] = tone ? CayData::GetToneMark(hookRule, tone) : hookRule;
 return true;
        }
        
        if (!CayData::IsVowel(loBase)) {
            continue;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// ApplyToneMarks
//
// Applies or changes the tone mark on the appropriate vowel of _text[].
// If the same tone is applied twice, removes it (toggle).
// ---------------------------------------------------------------------------
bool TelexEngine::ApplyToneMarks(int toneIndex) {
    if (_textLen == 0) return false;

    // --- SMART BYPASS: Từ chối bỏ dấu nếu phát hiện các nguyên âm rời rạc ---
    // Ví dụ "remix", có 'e' và 'i' cách nhau bởi 'm'. Điều này không tồn tại trong 1 âm tiết tiếng Việt.
    int firstVowel = -1, lastVowel = -1, vowelCount = 0;
    for (int i = 0; i < _textLen; i++) {
        if (CayData::IsVowel(_text[i])) {
            if (firstVowel == -1) firstVowel = i;
            lastVowel = i;
            vowelCount++;
        }
    }
    if (vowelCount > 1 && (lastVowel - firstVowel >= vowelCount)) {
        return false; // Bỏ qua, nhả lại ký tự thô (x, s, f, r, j, z)
    }
    // ------------------------------------------------------------------------

    int currentTone = 0;
    int tonePos = -1;

    // 1. Identify if the word currently has a tone and where it is
    for (int i = 0; i < _textLen; i++) {
        wchar_t c = _text[i];
        wchar_t base = CayData::StripTone(c);
        if (base != c) {
            tonePos = i;
            for (int t = 1; t <= 5; t++) {
                if (CayData::GetToneMark(base, t) == c || 
                    CayData::GetToneMark(ToLowerViet(base), t) == ToLowerViet(c)) {
                    currentTone = t;
                    break;
                }
            }
            break;
        }
    }

    // 2. Handle 'z' key (toneIndex == 0)
    if (toneIndex == 0) {
        if (currentTone > 0) {
            _text[tonePos] = CayData::StripTone(_text[tonePos]); // Remove tone
            _toneIndex = -1;

            return true; // Consumed 'z', do not append it
        }
        return false; // No tone to remove, return false so 'z' gets appended normally
    }

    // 3. Handle double-typing the SAME tone key (Undo tone and append raw key)
    if (currentTone == toneIndex) {
        _text[tonePos] = CayData::StripTone(_text[tonePos]); // Remove tone
        _toneIndex = -1;

        return false; // Return false so the raw tone key (e.g., 's') gets appended
    }

    // --- TÍNH NĂNG 2: AUTO HOOK UO -> ƯƠ ---
    // Chỉ kích hoạt nếu user bấm dấu thanh (s, f, r, x, j) và không phải là xóa dấu (z)
    if (toneIndex > 0) {
        for (int i = 0; i < _textLen - 1; i++) {
            wchar_t v1 = ToLowerViet(CayData::StripTone(_text[i]));
            wchar_t v2 = ToLowerViet(CayData::StripTone(_text[i+1]));
            
            // Cụm uo chỉ cần được bỏ 1 lần là thành ươ luôn
            if ((v1 == L'u' || v1 == L'\u01b0') && (v2 == L'o' || v2 == L'\u01a1')) {
                
                // Kiểm tra điều kiện uơ (th, h, q, kh và không có phụ âm cuối)
                bool isUoException = false;
                bool hasAnyCharAfter = (i + 1 < _textLen - 1);
                if (!hasAnyCharAfter) {
                    if (i > 0) {
                        wchar_t p1 = ToLowerViet(CayData::StripTone(_text[i - 1]));
                        if (p1 == L'h') {
                            isUoException = true;
                            if (i > 1) {
                                wchar_t p2 = ToLowerViet(CayData::StripTone(_text[i - 2]));
                                if (p2 == L't' || p2 == L'k') {
                                    isUoException = true; // th, kh
                                } else if (p2 >= L'a' && p2 <= L'z') {
                                    isUoException = false; // ch, ph, nh, gh...
                                }
                            }
                        } else if (p1 == L'q') {
                            isUoException = true; // q
                        }
                    }
                }

                if (isUoException) {
                    if (v1 == L'u' && v2 == L'\u01a1') continue; // already uơ
                    
                    bool isUpper1 = (_text[i] == ToUpperViet(_text[i]) && _text[i] != ToLowerViet(_text[i]));
                    bool isUpper2 = (_text[i+1] == ToUpperViet(_text[i+1]) && _text[i+1] != ToLowerViet(_text[i+1]));
                    
                    _text[i]   = isUpper1 ? L'U' : L'u'; // U / u
                    _text[i+1] = isUpper2 ? L'\u01A0' : L'\u01a1'; // Ơ / ơ
                    tonePos = -1;
                } else {
                    if (v1 == L'\u01b0' && v2 == L'\u01a1') continue; // already ươ

                    bool isUpper1 = (_text[i] == ToUpperViet(_text[i]) && _text[i] != ToLowerViet(_text[i]));
                    bool isUpper2 = (_text[i+1] == ToUpperViet(_text[i+1]) && _text[i+1] != ToLowerViet(_text[i+1]));
                    
                    _text[i]   = isUpper1 ? L'\u01AF' : L'\u01B0'; // Ư / ư
                    _text[i+1] = isUpper2 ? L'\u01A0' : L'\u01a1'; // Ơ / ơ
                    tonePos = -1; 
                }
                break;
            }
        }
    }
    // ---------------------------------------

    // 4. Apply or replace tone
    int targetPos = (tonePos >= 0) ? tonePos : FindTonePosition();
    if (targetPos >= 0) {
        wchar_t originalChar = _text[targetPos];
        // Kiểm tra xem chữ gốc có phải là chữ IN HOA không
        bool isUpper = (originalChar == ToUpperViet(originalChar) && originalChar != ToLowerViet(originalChar));

        wchar_t base = CayData::StripTone(originalChar);
        wchar_t baseLo = ToLowerViet(base); // Đưa về chữ thường để lấy dấu trong thư viện

        wchar_t tonedLo = CayData::GetToneMark(baseLo, toneIndex);
        if (tonedLo != L'\0') {
            // Nâng lên lại IN HOA nếu cần
            _text[targetPos] = isUpper ? ToUpperViet(tonedLo) : tonedLo;
            _toneIndex = toneIndex;

            return true;
        }
    }

    return false;
}

// ---------------------------------------------------------------------------
// OnKeyDown – main entry point
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// ApplyContext / RememberPrevWord – xem khai báo trong CayEngine.h.
// ---------------------------------------------------------------------------
static bool SameText(const wchar_t* a, int alen, const wchar_t* b, int blen) {
    if (alen != blen) return false;
    for (int i = 0; i < alen; i++) if (a[i] != b[i]) return false;
    return true;
}

bool TelexEngine::RawIfChanged(wchar_t* raw) const {
    if (_bufferCount == 0) return false;
    bool same = (_textLen == _bufferCount);
    for (int i = 0; i < _bufferCount; i++) {
        if (!IsAlpha(_buffer[i].raw)) return false;
        raw[i] = ToLowerViet(_buffer[i].raw);
        if (same && ToLowerViet(_text[i]) != raw[i]) same = false;
    }
    raw[_bufferCount] = L'\0';
    return !same;
}

bool TelexEngine::ApplyMeaningless() {
    wchar_t raw[MAX_BUFFER], low[MAX_BUFFER];
    if (!OnMeaninglessLookup || !RawIfChanged(raw)) return false;
    for (int i = 0; i < _textLen; i++) low[i] = ToLowerViet(_text[i]);
    low[_textLen] = L'\0';
    if (!OnMeaninglessLookup(low, _textLen)) return false;
    FallbackToRaw();
    return true;
}

bool TelexEngine::ApplyContext() {
    wchar_t raw[MAX_BUFFER];
    if (_ctxTextLen == 0 || !OnContextLookup || !RawIfChanged(raw)) return false;
    if (!OnContextLookup(_prevText, _ctxTextLen, raw, _bufferCount, false) &&
        !(_ctxRawLen > 0 && OnContextLookup(_prevRaw, _ctxRawLen, raw, _bufferCount, true))) return false;
    FallbackToRaw();
    return true;
}

void TelexEngine::RememberPrevWord() {
    _prevTextLen = _prevRawLen = 0;
    for (int i = 0; i < _textLen; i++) _prevText[_prevTextLen++] = ToLowerViet(_text[i]);
    _prevText[_prevTextLen] = L'\0';
    bool alpha = true;
    for (int i = 0; i < _bufferCount && alpha; i++) {
        if (!IsAlpha(_buffer[i].raw)) alpha = false;
        else _prevRaw[_prevRawLen++] = ToLowerViet(_buffer[i].raw);
    }
    if (!alpha || SameText(_prevRaw, _prevRawLen, _prevText, _prevTextLen)) _prevRawLen = 0;
    _prevRaw[_prevRawLen] = L'\0';
}

// ---------------------------------------------------------------------------
// ApplyAutoRestore – trả từ tiếng Anh bị bỏ dấu nhầm về đúng phím đã gõ (sure -> sủe -> sure).
// Khôi phục khi kết quả KHÔNG thể là âm tiết tiếng Việt thật:
//  - cách cũ: không khớp cấu trúc âm tiết và trông giống từ tiếng Anh (IsLikelyEnglishWord);
//  - cách mới: các phím gõ là một từ trong danh sách tiếng Anh (OnEnglishWord) và kết quả vi phạm luật
//    âm tiết khắt khe, hoặc mang dấu huyền/hỏi/ngã mà tận cùng c, ch, p, t.
// Âm tiết tiếng Việt hợp lệ luôn thắng: "air" -> "ải" được giữ nếu "ải" hợp lệ.
// Chỉ áp dụng khi cả từ chỉ gồm chữ cái (không lẫn dấu câu, chữ số).
// ---------------------------------------------------------------------------
bool TelexEngine::ApplyDoubleToneEscape() {
    if (!autoRestoreEnabled || !OnEnglishWord || inputMethod != InputMethod::Telex || _bufferCount < 3) return false;
    int n = _bufferCount;
    wchar_t raw[MAX_BUFFER];
    for (int i = 0; i < n; i++) {
        if (!IsAlpha(_buffer[i].raw)) return false;
        raw[i] = ToLowerViet(_buffer[i].raw);
    }
    raw[n] = L'\0';
    wchar_t last = raw[n - 1];
    if (raw[n - 2] != last || CayData::GetToneIndex(last, inputMethod) <= 0) return false;   // s, f, r, x, j
    // Phím dấu đầu tiên phải đã bỏ dấu lên một nguyên âm; viết tắt không nguyên âm (cvss, vss, mrr) để nguyên.
    bool hasVowel = false;
    for (int i = 0; i < n - 2 && !hasVowel; i++) hasVowel = CayData::IsVowel(raw[i]);
    if (!hasVowel) return false;

    // Từ ngắn dùng nhiều hơn hẳn bản gõ đôi (as/ass, is/iss...): gõ đôi luôn là thoát.
    static const wchar_t* const kEscapeWins[] = { L"as", L"is", L"us", L"or", L"bar", L"car" };
    bool wins = false;
    for (const wchar_t* w : kEscapeWins) {
        int k = CayStrLen(w);
        if (k != n - 1) continue;
        bool same = true;
        for (int i = 0; i < k && same; i++) same = (raw[i] == w[i]);
        if (same) { wins = true; break; }
    }
    if (!wins) {
        if (OnEnglishWord(raw, n)) return false;       // pass, boss, mass, off: từ thật, để nguyên
        if (!OnEnglishWord(raw, n - 1)) return false;  // bỏ phím gõ đôi cũng không ra từ tiếng Anh
    }
    _bufferCount--;   // bỏ phím gõ đôi, giữ hoa thường như đã gõ
    FallbackToRaw();
    return true;
}

bool TelexEngine::ApplyAutoRestore() {
    if (!autoRestoreEnabled) return false;

    // camelCase, hoặc phím gõ không thể là chữ Việt (mormont, garageband): dấu hay chữ bị nuốt trước đó
    // (us -> ú trong useState, r -> dấu hỏi trong mormont) đều trả về đúng phím gõ.
    if (HasCamelCase() || IsImpossibleSyllable()) {
        bool changed = (_textLen != _bufferCount);
        for (int i = 0; i < _bufferCount; i++) {
            if (!IsAlpha(_buffer[i].raw)) return false;
            if (!changed && _text[i] != _buffer[i].raw) changed = true;
        }
        if (!changed) return false;
        FallbackToRaw();
        return true;
    }

    if (!CayData::HasVietnameseMark(_text, _textLen)) {
        // Không có dấu, nhưng engine có thể đã nuốt chữ khi gõ đôi phím dấu (affair -> afair, ass -> as).
        // Các phím gõ là từ tiếng Anh mà chữ hiện ra khác đi thì trả về đúng phím gõ.
        if (!OnEnglishWord || _bufferCount < 2) return false;
        wchar_t raw[MAX_BUFFER];
        bool same = (_textLen == _bufferCount);
        for (int i = 0; i < _bufferCount; i++) {
            wchar_t ch = _buffer[i].raw;
            if (!IsAlpha(ch)) return false;
            raw[i] = ToLowerViet(ch);
            if (same && ToLowerViet(_text[i]) != raw[i]) same = false;
        }
        raw[_bufferCount] = L'\0';
        if (same || !OnEnglishWord(raw, _bufferCount)) return false;
        FallbackToRaw();
        return true;
    }

    wchar_t textLo[MAX_BUFFER];
    int alphaLen = 0;
    for (int i = 0; i < _textLen; i++) {
        wchar_t c = ToLowerViet(CayData::StripTone(_text[i]));
        // Lọc để chỉ giữ lại chữ cái (a-z) hoặc chữ tiếng Việt (đ, nguyên âm)
        if (IsAlpha(c) || c == L'\u0111' /*đ*/ || CayData::IsVowel(c)) textLo[alphaLen++] = c;
    }
    textLo[alphaLen] = L'\0';
    if (alphaLen <= 0) return false;

    bool lenient = IsCompleteSyllable(textLo, alphaLen, allowExtraInitials, false);
    bool english = !lenient && IsLikelyEnglishWord(textLo, alphaLen);

    if (!english && OnEnglishWord) {
        // f, j, w, z đầu từ chỉ là kiểu gõ tắt (zui, jờ): thua từ tiếng Anh thật (farm, first, was, zero).
        bool strict = lenient && IsCompleteSyllable(textLo, alphaLen, false, true);
        if (strict) {
            // Âm tiết tận cùng c, ch, p, t chỉ mang dấu sắc hoặc nặng (không có ngang, huyền, hỏi, ngã).
            wchar_t last = textLo[alphaLen - 1];
            bool ptkc = (last == L'c' || last == L'p' || last == L't') ||
                        (alphaLen >= 2 && textLo[alphaLen - 2] == L'c' && last == L'h');
            if (ptkc && _toneIndex != 2 && _toneIndex != 5) strict = false;
        }
        if (!strict) {
            wchar_t raw[MAX_BUFFER];
            int n = 0;
            bool pure = (_bufferCount > 0);
            for (int i = 0; i < _bufferCount && pure; i++) {
                wchar_t ch = _buffer[i].raw;
                if (!IsAlpha(ch)) pure = false; else raw[n++] = ToLowerViet(ch);
            }
            raw[n] = L'\0';
            english = pure && n >= 2 && OnEnglishWord(raw, n);
        }
    }
    if (!english) return false;
    FallbackToRaw(); // Lập tức xóa từ có dấu trên màn hình, nhả lại text thô
    return true;
}

// ---------------------------------------------------------------------------
// ApplySpellFix – sửa lỗi gõ tiếng Anh cho cụm chữ cái ASCII cuối của từ.
// Bỏ qua: dưới 5 chữ, chữ hoa ngoài chữ đầu, từ trong từ điển gõ kỹ thuật,
// âm tiết tiếng Việt hợp lệ, hoặc cụm dính liền chữ tiếng Việt phía trước.
// ---------------------------------------------------------------------------
bool TelexEngine::ApplySpellFix(bool undoable) {
    if (!OnSpellFix || inputMethod != InputMethod::Telex) return false;
    UpdateScreen(_text, _textLen); // màn hình phải đúng bằng _text trước khi xoá/chèn theo _text

    int start = _textLen;
    while (start > 0 && IsAlpha(_text[start - 1])) start--;
    int len = _textLen - start;
    if (len < 5 || len > MAX_BUFFER / 2) return false; // từ 4 chữ trở xuống hay là viết tắt (util, devs, ceph)
    if (start > 0) {
        wchar_t prev = ToLowerViet(_text[start - 1]);
        if (CayData::IsVowel(prev) || prev == L'đ') return false; // dính chữ tiếng Việt
    }

    wchar_t lower[MAX_BUFFER];
    for (int i = 0; i < len; i++) {
        wchar_t c = _text[start + i];
        if (i > 0 && c >= L'A' && c <= L'Z') return false;               // camelCase, HTML
        lower[i] = ToLowerViet(c);
    }
    lower[len] = L'\0';

    if (OnDictLookup && OnDictLookup(lower, len)) return false;
    if (IsCompleteSyllable(lower, len, allowExtraInitials)) return false; // trong, theo, thanh

    const wchar_t* fix = OnSpellFix(lower, len);
    if (!fix) return false;
    int fixLen = CayStrLen(fix);
    if (fixLen <= 0 || start + fixLen >= MAX_BUFFER) return false;

    wchar_t out[MAX_BUFFER];
    for (int i = 0; i < fixLen; i++) out[i] = fix[i];
    if (_text[start] >= L'A' && _text[start] <= L'Z') out[0] = ToUpperViet(out[0]);

    if (undoable) {
        for (int i = 0; i < len; i++) _undoText[i] = _text[start + i];
        _undoTextLen = len;
        _undoEraseLen = fixLen + 1; // + dấu cách hệ điều hành gõ ngay sau
    }

    // Trên màn hình, cụm này đang đúng bằng _text[start..] (UpdateScreen hoặc FallbackToRaw).
    if (OnInjectText) OnInjectText(len, out, fixLen);
    for (int i = 0; i < fixLen; i++) _text[start + i] = out[i];
    _textLen = start + fixLen;
    _text[_textLen] = L'\0';
    return true;
}

// ---------------------------------------------------------------------------
// EndWordAtPunctuation – xem khai báo trong CayEngine.h.
// ---------------------------------------------------------------------------
void TelexEngine::EndWordAtPunctuation(bool apostrophe) {
    if (_bufferCount == 0) { ResetFull(); return; }

    if (ApplyDictionary()) { CommitWord(); return; }
    bool asTyped = ApplyContext() || ApplyMeaningless();
    if (!asTyped && !ApplyDoubleToneEscape()) ApplyAutoRestore();

    if (asTyped) {                // giữ đúng như gõ: không tự sửa lỗi gõ
    } else if (apostrophe) {
        // Dấu nháy đơn có thể nằm giữa từ: không tự sửa lỗi gõ (couldn't không thành could't), nhưng
        // trả "hasn", "doesn", "isn", "wasn"... về đúng chữ khi phần trước chữ n cuối là từ tiếng Anh.
        if (OnEnglishWord && _bufferCount >= 3) {
            wchar_t raw[MAX_BUFFER];
            bool pure = true, same = (_textLen == _bufferCount);
            for (int i = 0; i < _bufferCount && pure; i++) {
                wchar_t ch = _buffer[i].raw;
                if (!IsAlpha(ch)) pure = false;
                else {
                    raw[i] = ToLowerViet(ch);
                    if (same && ToLowerViet(_text[i]) != raw[i]) same = false;
                }
            }
            raw[_bufferCount] = L'\0';
            if (pure && !same && raw[_bufferCount - 1] == L'n' &&
                OnEnglishWord(raw, _bufferCount - 1) && !OnEnglishWord(raw, _bufferCount)) {
                FallbackToRaw();
            }
        }
    } else {
        ApplySpellFix(false);
    }
    CommitWord();
}

void TelexEngine::OnKeyDown(Cay::KeyEvent& e) {
    // Shift giữa từ (DevOps) hay giữa hai từ (It Is) không làm gì: từ đang gõ và chữ đứng trước giữ nguyên.
    if (e.keyCode == Cay::KeyCode::Shift) return;

    // Hoàn tác tự sửa chỉ có hiệu lực với Backspace gõ ngay sau đó.
    if (e.keyCode != Cay::KeyCode::Backspace) _undoEraseLen = 0;

    // Chữ đứng trước chỉ còn hiệu lực qua chữ cái và đúng một dấu cách.
    _ctxTextLen = _prevTextLen;
    _ctxRawLen = _prevRawLen;
    if (e.keyCode < Cay::KeyCode::KeyA || e.keyCode > Cay::KeyCode::KeyZ) _prevTextLen = _prevRawLen = 0;

    // 0. Reset state on Navigation or Control keys to prevent buffer desync
    if (e.keyCode == Cay::KeyCode::Escape ||
       (e.keyCode >= Cay::KeyCode::PageUp && e.keyCode <= Cay::KeyCode::Down)) { 
        // Cay::KeyCode::PageUp (33) to Cay::KeyCode::Down (40) covers PageUp, PageDown, End, Home, Left, Up, Right, Down
        ResetState();
        _canRestore = false;
        return;
    }

    Cay::KeyCode vk = e.keyCode;

    // -----------------------------------------------------------------------
    // 1. Non-alpha keys that reset or terminate the current word.
    // -----------------------------------------------------------------------
    switch (vk) {
    case Cay::KeyCode::Backspace:
        if (_bufferCount == 0 && _undoEraseLen > 0) {
            // Vừa tự sửa + dấu cách: xoá cả hai, trả lại chữ gốc người dùng đã gõ.
            if (OnInjectText) OnInjectText(_undoEraseLen, _undoText, _undoTextLen);
            _undoEraseLen = 0;
            _canRestore = false;
            e.handled = true;
            return;
        }
        if (_bufferCount == 0 && _canRestore) {
            // Restore state
            _bufferCount = _savedBufferCount;
            for (int i = 0; i < _bufferCount; i++) _buffer[i] = _savedBuffer[i];
            
            _textLen = _savedTextLen;
            for (int i = 0; i < _textLen; i++) _text[i] = _savedText[i];
            
            _toneIndex = _savedToneIndex;
            
            // Sync output state with restored text (so UpdateScreen works properly on next keystroke)
            _lastOutputLen = _savedTextLen;
            for (int i = 0; i < _savedTextLen; i++) _lastOutput[i] = _savedText[i];
            _lastOutput[_lastOutputLen] = L'\0';
            
            _canRestore = false;
            // DO NOT set e.handled = true here. We let the OS physically delete the Space character.
            return;
        }

        if (_bufferCount > 0) {
            e.handled = true; // suppress the raw backspace
            _canRestore = false;

            // Màn hình đang hiện chữ gốc (RenderWord nhận ra từ khi đang gõ): xoá đúng một phím gốc,
            // từ còn lại giữ nguyên chữ gốc như người dùng đang thấy (meeting -> meetin, không ra mêtin).
            bool showsRaw = (_lastOutputLen != _textLen);
            for (int i = 0; !showsRaw && i < _textLen; i++) showsRaw = (_lastOutput[i] != _text[i]);
            if (showsRaw) {
                _bufferCount--;
                for (int i = 0; i < _bufferCount; i++) _text[i] = _buffer[i].raw;
                _textLen = _bufferCount;
                _text[_textLen] = L'\0';
                _toneIndex = -1;
                UpdateScreen(_text, _textLen);
                return;
            }

            // Save visual output state
            int savedLastOutputLen = _lastOutputLen;
            wchar_t savedLastOutput[MAX_BUFFER];
            for (int i = 0; i < savedLastOutputLen; i++) savedLastOutput[i] = _lastOutput[i];

            MyKey tempBuffer[MAX_BUFFER];
            int tempCount = _bufferCount;
            for (int i = 0; i < tempCount; i++) tempBuffer[i] = _buffer[i];

            // --- DRY RUN: replay all keys, tracking dependencies ---
            int createsIndex[MAX_BUFFER];       // which visual index each key created (-1 if none)
            int numModified[MAX_BUFFER];         // how many visual indices each key modified
            bool touchesTarget[MAX_BUFFER];      // does key i modify the LAST visual index?

            ResetState();

            for (int i = 0; i < tempCount; i++) {
                createsIndex[i] = -1;
                numModified[i] = 0;
                touchesTarget[i] = false;

                int oldTextLen = _textLen;
                wchar_t oldText[MAX_BUFFER];
                for (int j = 0; j < oldTextLen; j++) oldText[j] = _text[j];

                ReplayKey(tempBuffer[i].raw);

                // Hybrid tracking: detect all changes
                int target = _textLen - 1;  // last visual index after this key
                for (int j = 0; j < _textLen && j < MAX_BUFFER; j++) {
                    if (j >= oldTextLen || _text[j] != oldText[j]) {
                        numModified[i]++;
                    }
                }
                if (_textLen > oldTextLen) {
                    createsIndex[i] = _textLen - 1;
                    // Creation is not a modification — subtract if counted
                    if (numModified[i] > 0) numModified[i]--;
                }
            }

            // Re-check: which keys touch the FINAL visual index?
            int targetVisualIndex = _textLen - 1;
            if (targetVisualIndex >= 0) {
                // We need to know which keys modified targetVisualIndex.
                // Re-run a quick check: replay again, this time only tracking target.
                ResetState();
                for (int i = 0; i < tempCount; i++) {
                    int oldTextLen = _textLen;
                    wchar_t oldChar = (targetVisualIndex < _textLen) ? _text[targetVisualIndex] : 0;

                    ReplayKey(tempBuffer[i].raw);

                    wchar_t newChar = (targetVisualIndex < _textLen) ? _text[targetVisualIndex] : 0;
                    if (oldChar != newChar && createsIndex[i] != targetVisualIndex) {
                        touchesTarget[i] = true;
                    }
                }
            }

            // --- FIND KEYS TO DELETE ---
            bool deleteKey[MAX_BUFFER] = {false};
            bool foundAny = false;

            if (targetVisualIndex >= 0) {
                for (int i = 0; i < tempCount; i++) {
                    if (createsIndex[i] == targetVisualIndex) {
                        deleteKey[i] = true;
                        foundAny = true;
                    }
                    if (touchesTarget[i] && numModified[i] <= 1) {
                        deleteKey[i] = true;
                        foundAny = true;
                    }
                }
            }
            if (!foundAny && tempCount > 0) {
                deleteKey[tempCount - 1] = true;
            }

            // --- FILTER + ACTUAL REPLAY ---
            ResetState();
            for (int i = 0; i < tempCount; i++) {
                if (!deleteKey[i]) ReplayKey(tempBuffer[i].raw);
            }

            // Restore visual output state
            _lastOutputLen = savedLastOutputLen;
            for (int i = 0; i < savedLastOutputLen; i++) _lastOutput[i] = savedLastOutput[i];
            _lastOutput[_lastOutputLen] = L'\0';

            RenderWord();
        }
        return;

    case Cay::KeyCode::Escape:
        ResetFull();
        return;

    case Cay::KeyCode::Enter:
    case Cay::KeyCode::Tab:
    case Cay::KeyCode::Space:
        if (_bufferCount > 0) {
            _text[_textLen] = L'\0';
            // --- MACRO CHECK ---
            if (OnMacroLookup) {
                const wchar_t* macroResult = OnMacroLookup(_text);
                if (macroResult) {
                    // Cập nhật text thành kết quả macro
                    int len = 0;
                    while (macroResult[len] && len < MAX_BUFFER - 1) {
                        _text[len] = macroResult[len];
                        len++;
                    }
                    _text[len] = L'\0';
                    _textLen = len;
                    UpdateScreen(_text, _textLen);
                    CommitWord();
                    return;
                }
            }

            // --- TỪ ĐIỂN GÕ KỸ THUẬT (sau macro, trước auto restore) ---
            if (ApplyDictionary()) {
                if (vk == Cay::KeyCode::Space) RememberPrevWord();
                CommitWord();
                return;
            }

            // --- CẶP CHỮ VỚI CHỮ ĐỨNG TRƯỚC, rồi TỰ KHÔI PHỤC TỪ TIẾNG ANH (trước tự sửa lỗi gõ) ---
            bool asTyped = ApplyContext() || ApplyMeaningless();
            if (!asTyped && !ApplyDoubleToneEscape()) ApplyAutoRestore();
            // --- TỰ SỬA LỖI GÕ TIẾNG ANH (hoàn tác bằng Backspace chỉ sau dấu cách) ---
            if (!asTyped) ApplySpellFix(vk == Cay::KeyCode::Space);
            if (vk == Cay::KeyCode::Space) RememberPrevWord();
            CommitWord();
        }
        else ResetFull();
        return;

    case Cay::KeyCode::Left: case Cay::KeyCode::Right: case Cay::KeyCode::Up: case Cay::KeyCode::Down:
    case Cay::KeyCode::Home: case Cay::KeyCode::End:  case Cay::KeyCode::PageUp: case Cay::KeyCode::PageDown:
    case Cay::KeyCode::Delete:
        ResetFull();
        return;
    default:
        break;
    }

    // -----------------------------------------------------------------------
    // 2. Only process printable ASCII alpha characters.
    // -----------------------------------------------------------------------
    if (vk < Cay::KeyCode::KeyA || vk > Cay::KeyCode::KeyZ) {
        if (e.character == 0) {
            if (e.boundary) EndWordAtPunctuation(e.boundary == 2);
            else ResetFull();
            return;
        }
        
        // Non-alpha printable (digits, punctuation)
        if (_bufferCount > 0) {
            _text[_textLen] = L'\0';
            // --- MACRO CHECK ---
            if (OnMacroLookup) {
                const wchar_t* macroResult = OnMacroLookup(_text);
                if (macroResult) {
                    int len = 0;
                    while (macroResult[len] && len < MAX_BUFFER - 1) {
                        _text[len] = macroResult[len];
                        len++;
                    }
                    _text[len] = L'\0';
                    _textLen = len;
                    UpdateScreen(_text, _textLen);
                    CommitWord();
                    return;
                }
            }
            // --- TỪ ĐIỂN GÕ KỸ THUẬT: từ kết thúc tại đây, dấu câu bắt đầu từ mới ---
            if (ApplyDictionary()) {
                CommitWord();
            } else {
                bool asTyped = ApplyContext() || ApplyMeaningless();
                if (!asTyped && !ApplyDoubleToneEscape()) ApplyAutoRestore();
                if (!asTyped && ApplySpellFix(false)) CommitWord();
            }
        }
        // Fall through to put punctuation into buffer, maintaining 1-1 backspace mapping
    }

    // Determine the actual character pressed (respecting Shift).
    wchar_t ch = e.character;
    wchar_t lo = ToLowerViet(ch);

    // -----------------------------------------------------------------------
    // 3. Guard: buffer overflow -> fall through as plain text.
    // -----------------------------------------------------------------------
    if (_bufferCount >= MAX_BUFFER - 1 || _textLen >= MAX_BUFFER - 1) {
        ResetFull();
        // Do NOT set e.handled = true here, let the OS handle the keystroke naturally
        return;
    }

    // -----------------------------------------------------------------------
    // 4. Record raw keystroke.
    // -----------------------------------------------------------------------
    if (_bufferCount == 0) _canRestore = false;

    // -----------------------------------------------------------------------
    // 4–6. Record + Try modifiers + Fallback append (single function).
    // -----------------------------------------------------------------------
    ReplayKey(ch);

    // -----------------------------------------------------------------------
    // 7. Sync screen (Centralized Rendering)
    // -----------------------------------------------------------------------
    e.handled = true;
    RenderWord();
}

// ---------------------------------------------------------------------------
// RenderWord – xem khai báo trong CayEngine.h.
// ---------------------------------------------------------------------------
void TelexEngine::RenderWord() {
    // Chữ đang hiện còn có thể là chữ Việt (tô, đ, trê...) thì để nguyên tới hết từ, tránh chớp
    // "too", "dd", "tree" khi đang gõ "tôi", "đi", "trên".
    bool mayBeViet = true;
    if (_bufferCount >= 2 && inputMethod == InputMethod::Telex) {
        wchar_t lo[MAX_BUFFER];
        int n = 0;
        bool hasVowel = false;
        for (int i = 0; i < _textLen; i++) {
            wchar_t c = ToLowerViet(CayData::StripTone(_text[i]));
            if (CayData::IsVowel(c)) hasVowel = true;
            if (IsAlpha(c) || c == L'đ' || CayData::IsVowel(c)) lo[n++] = c;
        }
        lo[n] = L'\0';
        mayBeViet = !hasVowel || (n > 0 && IsCompleteSyllable(lo, n, false, true));   // f/j/w/z: như ApplyAutoRestore
    }
    if (!mayBeViet) {
        TelexEngine sim = *this;
        sim.OnInjectText = nullptr;
        if (sim.ApplyDictionary() || sim.ApplyAutoRestore()) {
            UpdateScreen(sim._text, sim._textLen);
            return;
        }
    }
    UpdateScreen(_text, _textLen);
}

// ---------------------------------------------------------------------------
// OnKeyUp – currently unused; reserved for future modifier tracking.
// ---------------------------------------------------------------------------
void TelexEngine::OnKeyUp(Cay::KeyEvent& e) {
    // No-op for now.
    (void)e;
}

} // namespace Cay





