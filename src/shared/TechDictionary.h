#pragma once

#include <functional>
#include <string>

// Từ điển gõ kỹ thuật của Zonkey: danh sách từ luôn được giữ nguyên như đã gõ.
//
// - Danh sách có sẵn (src/shared/data/zonkey-dict.txt) được nhúng vào file chạy.
// - Người dùng có một file riêng: zonkey-dict.txt. Mỗi dòng một từ để thêm, hoặc "-từ"
//   để bỏ một từ có sẵn. Dòng bắt đầu bằng # là ghi chú.
// - Chỉ nhận chữ a-z, tối đa 63 ký tự; dòng không hợp lệ bị bỏ qua.
//
// Phần xử lý văn bản dùng chung cho Windows và macOS (TechDictionaryCore.cpp). Phần đọc file và
// tài nguyên nhúng riêng cho từng nền tảng.
namespace TechDictionary {

// Gọi fn(từ, bỏ) cho mỗi dòng hợp lệ trong `utf8`. bỏ = dòng bắt đầu bằng '-'.
void ForEachWord(const std::string& utf8, const std::function<void(const std::wstring&, bool)>& fn);

// Thay toàn bộ danh sách bằng nội dung `utf8` (định dạng danh sách có sẵn: các dòng "-từ" bị bỏ qua).
void LoadFromText(const std::string& utf8);

// Áp dụng từ của người dùng lên danh sách hiện tại: "từ" để thêm, "-từ" để bỏ.
void ApplyUserText(const std::string& utf8);

// Gọi fn(L"chữ_trước từ", bỏ) cho mỗi dòng cặp chữ: "tuổi teen", "have been" (đúng một dấu cách,
// chữ trước được có dấu, từ sau chỉ chữ a-z, hoặc * cho mọi từ). "- tuổi teen" để bỏ một cặp có sẵn.
void ForEachPair(const std::string& utf8, const std::function<void(const std::wstring&, bool)>& fn);

// Gọi fn(chữ, bỏ) cho mỗi dòng chỉ có một chữ Việt có dấu (tến, óp): chữ Việt vô nghĩa, gõ ra chữ này
// thì trả về đúng phím đã gõ. "- tến" để bỏ một chữ có sẵn.
void ForEachMeaningless(const std::string& utf8, const std::function<void(const std::wstring&, bool)>& fn);

// Khớp chữ ký Cay::TelexEngine::MeaninglessFunc. `text` viết thường, có dấu.
bool IsMeaningless(const wchar_t* text, int len);

// Khớp chữ ký Cay::TelexEngine::DictLookupFunc. `word` là chữ thường a-z.
bool Contains(const wchar_t* word, int len);

// Khớp chữ ký Cay::TelexEngine::ContextLookupFunc: cặp (chữ trước, từ) có trong từ điển không.
// Dòng "the *": mọi từ đứng sau chữ the (chữ đang hiện, không xét phím đã gõ khi prevIsKeys).
bool ContainsPair(const wchar_t* prev, int prevLen, const wchar_t* word, int wordLen, bool prevIsKeys);

int Count();

#ifdef _WIN32
// --- Chỉ có trên Windows (TechDictionaryWin.cpp) ---

// Thay toàn bộ danh sách bằng nội dung file. Không đọc được thì danh sách rỗng.
void LoadFromFile(const std::wstring& path);

// Thay toàn bộ danh sách bằng danh sách nhúng trong file chạy. Trả về false nếu không có.
bool LoadBundled();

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
#endif

} // namespace TechDictionary
