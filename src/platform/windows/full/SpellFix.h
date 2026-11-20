#pragma once

#include <string>

// Tự sửa lỗi gõ tiếng Anh: tìm từ đúng cách đúng một lỗi gõ (thiếu, thừa, nhầm một chữ,
// hoặc đảo hai chữ cạnh nhau) trong danh sách từ tiếng Anh nhúng trong file chạy.
namespace SpellFix {

// Nạp danh sách từ dạng văn bản: mỗi dòng một từ a-z; dòng "#-- less common" ngăn cách
// từ thông dụng (phía trên) với từ ít dùng (phía dưới); dòng khác bắt đầu bằng # là ghi chú.
void LoadFromText(const std::string& utf8);

// Nạp danh sách nhúng trong file chạy (english-words.txt). Trả về false nếu không có.
bool LoadBundled();

bool IsWord(const std::wstring& lowerWord);

// Từ sửa cho `lowerWord` (chữ thường a-z), hoặc chuỗi rỗng nếu không có hay không chắc.
std::wstring Suggest(const std::wstring& lowerWord);

// Khớp chữ ký Cay::TelexEngine::SpellFixFunc: trả về con trỏ tới từ sửa (chữ thường), hoặc nullptr.
const wchar_t* Lookup(const wchar_t* lowerWord, int len);

// Khớp chữ ký Cay::TelexEngine::EnglishWordFunc: `lowerWord` có trong danh sách từ tiếng Anh không.
bool IsWordLookup(const wchar_t* lowerWord, int len);

int Count();

} // namespace SpellFix
