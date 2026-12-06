#pragma once
#include "CayData.h"
#include "CayTypes.h"

namespace Cay {

// ---------------------------------------------------------------------------
// MyKey – bản ghi compact của một phím thô + ký tự nó tạo ra
// trong output buffer (có thể khác với phím thô sau khi transform).
// ---------------------------------------------------------------------------
struct MyKey {
    wchar_t raw;       // Ký tự thô người dùng gõ (ví dụ 'a', 'w', 's')
    wchar_t output;    // Ký tự hiện tại trong output text
};

// ---------------------------------------------------------------------------
// TelexEngine
//
// State machine xử lý Telex chính.
// Sở hữu:
//   _buffer[MAX_BUFFER]  – bản ghi phím thô
//   _bufferCount         – số entry hợp lệ trong _buffer
//   _text[MAX_BUFFER]    – ký tự output hiện tại (đã được inject)
//   _textLen             – độ dài của _text
//
// Tất cả xử lý được thực hiện qua backward-scan (QUY TẮC 3).
// Không cấp phát động, không STL, không CRT.
// ---------------------------------------------------------------------------
class TelexEngine {
public:
    TelexEngine();

    // Được gọi mỗi khi keydown (main.cpp delegate đến đây).
    void OnKeyDown(Cay::KeyEvent& e);

    // Được gọi mỗi khi keyup (hiện tại không làm gì, dành cho tương lai).
    void OnKeyUp(Cay::KeyEvent& e);

    // Hard reset: flush buffer và discard tất cả state.
    void ResetFull();

    // Commit từ hiện tại: lưu state để recall, sau đó reset.
    void CommitWord();

    typedef const wchar_t* (*MacroLookupFunc)(const wchar_t* input);
    MacroLookupFunc OnMacroLookup = nullptr;

    // Từ điển gõ kỹ thuật: `word` là chuỗi phím gốc của từ vừa gõ (chữ thường a-z,
    // null-terminated). Trả về true thì engine giữ nguyên chữ người dùng đã gõ.
    typedef bool (*DictLookupFunc)(const wchar_t* word, int len);
    DictLookupFunc OnDictLookup = nullptr;

    // Tự sửa lỗi gõ tiếng Anh: nhận từ chữ thường a-z, trả về từ sửa (chữ thường) hoặc nullptr.
    // nullptr = tắt tính năng.
    typedef const wchar_t* (*SpellFixFunc)(const wchar_t* lowerWord, int len);
    SpellFixFunc OnSpellFix = nullptr;

    // Từ này (chữ thường a-z, là các phím đã gõ) có phải một từ tiếng Anh không. Dùng để quyết
    // định trả từ về dạng gốc khi kết quả bỏ dấu không thể là âm tiết tiếng Việt (sure -> sủe).
    typedef bool (*EnglishWordFunc)(const wchar_t* lowerWord, int len);
    EnglishWordFunc OnEnglishWord = nullptr;

    // Cặp chữ trong từ điển ("tuổi teen", "have been"): `prev` là chữ đứng trước (chữ thường, có dấu
    // như đã hiện, hoặc phím đã gõ), `word` là phím gõ của từ vừa xong (chữ thường a-z). Trả về true
    // thì từ vừa xong giữ nguyên phím đã gõ. Chỉ xét khi hai từ cách nhau đúng một dấu cách.
    // `prevIsKeys`: prev là phím đã gõ (không phải chữ đang hiện) – khi đó không xét cặp "the *".
    typedef bool (*ContextLookupFunc)(const wchar_t* prev, int prevLen, const wchar_t* word, int wordLen, bool prevIsKeys);
    ContextLookupFunc OnContextLookup = nullptr;

    // Chữ Việt vô nghĩa (tến, óp, thát): `text` là chữ đang hiện, viết thường, có dấu. Trả về true thì
    // từ được trả về đúng phím đã gõ (teens, ops, thats).
    typedef bool (*MeaninglessFunc)(const wchar_t* text, int len);
    MeaninglessFunc OnMeaninglessLookup = nullptr;

    InjectTextFunc OnInjectText = nullptr;

    bool autoRestoreEnabled = true;
    // Cho phép f, j, w, z làm phụ âm đầu (zui zẻ, fải, jờ). Tắt: từ bắt đầu bằng 4 chữ này là tiếng Anh.
    bool allowExtraInitials = false;
    InputMethod inputMethod = InputMethod::Telex;

private:
    MyKey _buffer[MAX_BUFFER];
    int   _bufferCount;

    wchar_t _text[MAX_BUFFER];
    int     _textLen;

    // Chỉ số dấu hiện tại (0–5) được áp dụng cho từ này, hoặc -1 nếu không có.
    int  _toneIndex;

    // Tracking output để update màn hình chính xác (tính toán diff chính xác)
    wchar_t _lastOutput[MAX_BUFFER];
    int     _lastOutputLen;

    // State recall từ
    MyKey   _savedBuffer[MAX_BUFFER];
    int     _savedBufferCount;
    wchar_t _savedText[MAX_BUFFER];
    int     _savedTextLen;

    // Hoàn tác tự sửa: chữ gốc người dùng gõ, và số ký tự cần xoá (từ đã sửa + dấu cách).
    // _undoEraseLen = 0 nghĩa là không có gì để hoàn tác.
    wchar_t _undoText[MAX_BUFFER];
    int     _undoTextLen;
    int     _undoEraseLen;
    int     _savedToneIndex;
    bool    _canRestore;

    // Chữ đứng trước (chữ thường) như đã hiện và phím đã gõ, nhớ khi từ kết thúc bằng dấu cách.
    // Độ dài 0 = không có. _ctx*Len: độ dài lúc nhận phím hiện tại (trước khi bị xoá).
    wchar_t _prevText[MAX_BUFFER];
    int     _prevTextLen;
    wchar_t _prevRaw[MAX_BUFFER];
    int     _prevRawLen;
    int     _ctxTextLen, _ctxRawLen;

    void SaveState();

    // Từ vừa xong cùng chữ đứng trước là một cặp trong từ điển (OnContextLookup): trả về phím đã gõ.
    bool ApplyContext();

    // Chữ đang hiện là chữ Việt vô nghĩa (OnMeaninglessLookup): trả về phím đã gõ.
    bool ApplyMeaningless();

    // Phím gõ (chữ thường) vào `raw` khi cả từ chỉ gồm chữ cái và chữ đang hiện khác phím gõ.
    bool RawIfChanged(wchar_t* raw) const;

    // Nhớ từ vừa xong làm chữ đứng trước cho từ sau (gọi trước CommitWord, khi kết thúc bằng dấu cách).
    void RememberPrevWord();

    // -----------------------------------------------------------------------
    // Các bước transform chính – tất cả mutate _text[] in place.
    // -----------------------------------------------------------------------

    // Xử lý phím dấu mũ đôi (aa->â, ee->ê, oo->ô, dd->đ).
    // Trả về true nếu phím được tiêu thụ như modifier phím đôi.
    bool ApplyDoubleKeys(wchar_t key);

    // Xử lý phím dấu mũ/dấu ngắn ('w').
    // Trả về true nếu phím được tiêu thụ như modifier dấu mũ.
    bool ApplyHookKeys(wchar_t key);

    // Áp dụng (hoặc thay đổi) dấu thanh vào output buffer.
    // Trả về true nếu dấu được áp dụng.
    bool ApplyToneMarks(int toneIndex);

    // Bỏ tất cả dấu thanh từ _text[], rewrite in place.
    void StripAllTones();

    // Tìm index nguyên âm ngoài cùng bên phải trong _text[0.._textLen)
    // là ứng viên tốt để nhận dấu thanh (quy tắc đặt dấu tiếng Việt).
    int FindTonePosition() const;

    // Update màn hình hiệu quả bằng cách tính toán backspaces chính xác
    void UpdateScreen(const wchar_t* newOutput, int newOutputLen);

    // Hiện từ đang gõ lên màn hình. Nhận từ ngay khi đang gõ: nếu kết thúc từ ở đây sẽ được trả về
    // chữ gốc (từ điển gõ kỹ thuật, hoặc từ tiếng Anh mà chữ có dấu không thể là tiếng Việt:
    // meeting -> mêting) thì hiện chữ gốc luôn. Chỉ đổi màn hình, không đổi trạng thái gõ: phím tiếp
    // theo vẫn bỏ dấu bình thường (thử trên một bản sao của engine).
    void RenderWord();

    // Commit từ hiện tại: inject _text[] để thay thế những gì user thấy.
    void Commit(int extraBs = 0);

    // Revert về input ASCII thô (fallback tiếng Anh).
    void FallbackToRaw();

    // Nếu cụm chữ cái cuối của từ đang gõ có trong từ điển (OnDictLookup),
    // hiển thị lại đúng các phím đã gõ cho cụm đó. Trả về true nếu đã áp dụng.
    bool ApplyDictionary();

    // Tự khôi phục từ tiếng Anh bị bỏ dấu nhầm về đúng phím đã gõ. Trả về true nếu đã khôi phục.
    bool ApplyAutoRestore();

    // Gõ hai lần cùng một phím dấu ở cuối từ (ass, beerr): thoát ra từ tiếng Anh, bỏ phím gõ đôi.
    // Chỉ chạy khi hết từ. Trả về true nếu đã áp dụng.
    bool ApplyDoubleToneEscape();

    // Dấu câu kết thúc từ (ứng dụng không dịch ra ký tự, nên không đi qua nhánh "ký tự không phải chữ"):
    // chạy từ điển, tự khôi phục và (trừ dấu nháy đơn) tự sửa lỗi gõ cho từ vừa gõ, rồi commit từ đó.
    // Phím dấu câu không bị engine chặn: hệ điều hành tự gõ nó ngay sau chữ đã sửa.
    void EndWordAtPunctuation(bool apostrophe);

    // Sửa lỗi gõ tiếng Anh cho cụm chữ cái cuối (qua OnSpellFix). `undoable`: cho phép
    // Backspace ngay sau dấu cách trả lại chữ gốc. Trả về true nếu đã sửa.
    bool ApplySpellFix(bool undoable);

    // Kiểm tra xem buffer hiện tại có trông giống từ tiếng Anh không
    // và nên bypass xử lý tiếng Việt.
    bool ShouldBypassWord() const;

    // Có chữ hoa đứng sau chữ thường trong từ đang gõ (useState, iPhone): tiếng Việt không viết như vậy.
    bool HasCamelCase() const;

    // Phím gõ không thể là một âm tiết tiếng Việt (taskb: sau nguyên âm chỉ có c, ch, m, n, ng, nh, p, t):
    // từ đó tới hết từ là tiếng Anh. Phím dấu s f r x j z và w không tính.
    bool IsImpossibleSyllable() const;

    // Reset internal state mà không gửi input nào.
    void ResetState();

    // Replay 1 phím thô vào engine (record + try modifiers + fallback append).
    // Dùng chung cho cả OnKeyDown lẫn Backspace replay, tránh duplicate logic.
    void ReplayKey(wchar_t ch);

    // Helpers
    static bool IsAlpha(wchar_t ch);
    static wchar_t ToLowerViet(wchar_t c);
    static wchar_t ToUpperViet(wchar_t c);
};

} // namespace Cay
