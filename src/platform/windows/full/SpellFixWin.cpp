// Phần của SpellFix chỉ có trên Windows: đọc danh sách từ tiếng Anh nhúng trong zonkey.exe.
// Thuật toán dùng chung nằm ở src/shared/SpellFixCore.cpp.
#include "SpellFix.h"

#include <windows.h>
#include "resource.h"

namespace SpellFix {

bool LoadBundled() {
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_ENGLISH_WORDS), MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    if (!res) { LoadFromText(std::string()); return false; }
    HGLOBAL data = LoadResource(nullptr, res);
    const char* bytes = data ? (const char*)LockResource(data) : nullptr;
    if (!bytes) { LoadFromText(std::string()); return false; }
    LoadFromText(std::string(bytes, SizeofResource(nullptr, res)));
    return true;
}

} // namespace SpellFix
