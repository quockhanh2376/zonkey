#pragma once

#include <string>

namespace Shortcut {

// Tạo (hoặc ghi đè) file shortcut .lnk tại `lnkPath` trỏ tới `targetExe`.
// Thư mục làm việc của shortcut là thư mục chứa `targetExe`.
bool Create(const std::wstring& lnkPath, const std::wstring& targetExe);

// Tạo "Zonkey.lnk" trên Desktop trỏ tới file đang chạy, đúng một lần cho mỗi người
// dùng (ghi nhớ trong registry). Người dùng xoá shortcut thì không tự tạo lại.
void CreateOnDesktopOnce();

} // namespace Shortcut
