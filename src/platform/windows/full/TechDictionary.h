#pragma once

#include <string>

// Từ điển gõ kỹ thuật của Zonkey: danh sách từ luôn được giữ nguyên như đã gõ.
//
// - Danh sách có sẵn (zonkey-dict.txt trong mã nguồn) được nhúng vào zonkey.exe.
// - Người dùng chỉ có một file: zonkey-dict.txt cạnh zonkey.exe. Mỗi dòng một từ để
//   thêm, hoặc "-từ" để bỏ một từ có sẵn. Dòng bắt đầu bằng # là ghi chú.
// - Chỉ nhận chữ a-z, tối đa 63 ký tự; dòng không hợp lệ bị bỏ qua.
namespace TechDictionary {

// Thay toàn bộ danh sách bằng nội dung `utf8` (định dạng danh sách có sẵn).
void LoadFromText(const std::string& utf8);

// Thay toàn bộ danh sách bằng nội dung file. Không đọc được thì danh sách rỗng.
void LoadFromFile(const std::wstring& path);

// Thay toàn bộ danh sách bằng danh sách nhúng trong file chạy. Trả về false nếu không có.
bool LoadBundled();

// Áp dụng từ của người dùng lên danh sách hiện tại: "từ" để thêm, "-từ" để bỏ.
void ApplyUserText(const std::string& utf8);
void ApplyUserFile(const std::wstring& path);

// Chuẩn bị file từ điển của người dùng trong thư mục `dir` (kết thúc bằng '\'):
// - zonkey-dict.txt kiểu cũ (danh sách có sẵn của bản <= 1.0.4) được đổi tên thành
//   zonkey-dict.old.txt;
// - từ trong zonkey-dict-user.txt (bản <= 1.0.4) được chuyển sang zonkey-dict.txt,
//   file cũ đổi tên thành zonkey-dict-user.old.txt;
// - chưa có zonkey-dict.txt thì tạo mới kèm hướng dẫn. File đã có thì không đụng tới.
void PrepareUserFile(const std::wstring& dir);

// Thư mục chứa file chạy, kết thúc bằng '\'.
std::wstring AppDir();

// zonkey-dict.txt cạnh file chạy.
std::wstring UserPath();

// Khớp chữ ký Cay::TelexEngine::DictLookupFunc. `word` là chữ thường a-z.
bool Contains(const wchar_t* word, int len);

int Count();

} // namespace TechDictionary
