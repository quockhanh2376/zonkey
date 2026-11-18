#pragma once

#include <string>

// Từ điển gõ kỹ thuật của Zonkey: danh sách từ luôn được giữ nguyên như đã gõ.
// File: UTF-8, mỗi dòng một từ (chỉ chữ a-z, tối đa 63 ký tự), dòng bắt đầu bằng #
// là ghi chú. Dòng không hợp lệ bị bỏ qua.
namespace TechDictionary {

// Thay toàn bộ danh sách hiện tại bằng nội dung `utf8`.
void LoadFromText(const std::string& utf8);

// Đọc file tại `path`. Không đọc được thì danh sách rỗng (tính năng tắt).
void LoadFromFile(const std::wstring& path);

// zonkey-dict.txt nằm cạnh file chạy.
std::wstring DefaultPath();

// Khớp chữ ký Cay::TelexEngine::DictLookupFunc. `word` là chữ thường a-z.
bool Contains(const wchar_t* word, int len);

int Count();

} // namespace TechDictionary
