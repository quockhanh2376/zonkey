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

// Thêm các từ trong file tại `path` vào danh sách hiện tại. Không có file thì thôi.
void AddFromFile(const std::wstring& path);

// Tạo file từ điển riêng (chỉ có phần hướng dẫn) tại `path` nếu chưa có.
// File đã tồn tại thì không đụng tới.
void CreateUserFileIfMissing(const std::wstring& path);

// zonkey-dict.txt nằm cạnh file chạy: danh sách kèm sẵn, bị ghi đè khi cập nhật app.
std::wstring DefaultPath();

// zonkey-dict-user.txt nằm cạnh file chạy: từ riêng của người dùng, app không ghi đè.
std::wstring UserPath();

// Khớp chữ ký Cay::TelexEngine::DictLookupFunc. `word` là chữ thường a-z.
bool Contains(const wchar_t* word, int len);

int Count();

} // namespace TechDictionary
