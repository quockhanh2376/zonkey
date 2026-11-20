#pragma once

#include <string>

namespace ZonkeyMac {

// Nạp hai danh sách nhúng trong Zonkey.app/Contents/Resources (từ điển gõ kỹ thuật, từ tiếng Anh),
// rồi áp file từ điển của người dùng lên trên. Trả về false nếu thiếu danh sách nhúng.
bool LoadData();

// ~/Library/Application Support/Zonkey/zonkey-dict.txt
std::string UserDictPath();

} // namespace ZonkeyMac
