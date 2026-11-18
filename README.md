Zonkey — Bộ gõ tiếng Việt cho dân kỹ thuật (Windows 11)
Zonkey tích hợp từ điển gõ kỹ thuật: giúp bạn gõ một mạch câu tiếng Việt lẫn từ tiếng Anh/IT mà không phải tắt bật bộ gõ.

gõ:  hoom qua tooi mowis download 1 app tuwf google
ra:  hôm qua tôi mới download 1 app từ google
Cách hoạt động: từ nào có trong file zonkey-dict.txt (đặt cạnh zonkey.exe) thì luôn hiện đúng như đã gõ. Từ được trả về dạng gốc khi bạn nhấn Space, Enter, Tab hoặc dấu câu.

Sửa từ điển: mở zonkey-dict.txt bằng Notepad, mỗi dòng một từ (chỉ chữ a-z), dòng bắt đầu bằng # là ghi chú. Lưu lại rồi khởi động lại Zonkey.

Cài đặt: tải zonkey.zip ở trang Releases, giải nén ra một thư mục rồi chạy zonkey.exe. Cập nhật thì giải nén đè lên thư mục cũ.

Từ riêng của bạn: lần chạy đầu Zonkey tự tạo file zonkey-dict-user.txt cạnh zonkey.exe (cùng định dạng). Các từ trong đó được cộng thêm vào danh sách kèm sẵn và không bị ghi đè khi cập nhật Zonkey.

Từ điển luôn thắng: nếu một từ trong từ điển trùng phím với từ tiếng Việt (ví dụ max và mã, host và hót), Zonkey chọn từ trong từ điển. Muốn gõ lại từ tiếng Việt đó thì xoá dòng tương ứng.

Build: cmake -S . -B build -G "Visual Studio 17 2022" -A x64, rồi cmake --build build --config Release --target zonkey. Chạy test: ctest --test-dir build -C Release.

Phạm vi
Zonkey hiện chỉ chạy trên Windows 11. Mã nguồn các nền tảng khác sẽ được phát triển và bổ sung từ điển gõ kỹ thuật trong các bản cập nhật sau.
