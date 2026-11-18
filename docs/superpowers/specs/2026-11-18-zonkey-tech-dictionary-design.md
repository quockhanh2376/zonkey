# Zonkey: gõ kỹ thuật bằng từ điển người dùng

Ngày: 2026-11-18. Trạng thái: chờ duyệt.

## Mục đích

Gõ một mạch câu tiếng Việt lẫn từ tiếng Anh/IT mà không phải tắt bật bộ gõ.
Ví dụ gõ `hoom qua tooi mowis download 1 app tuwf google` phải ra
`hôm qua tôi mới download 1 app từ google`. Hiện tại engine cho ra
`hôm qua tôi mới donload 1 app từ gôgle`; thử 165 từ IT thông dụng thì 43 từ sai.

## Mục tiêu

- Từ nào có trong từ điển thì luôn hiện đúng như đã gõ, ở mọi cửa sổ trên Windows 11.
- Từ điển là một file văn bản người dùng tự sửa; app kèm sẵn một file các từ IT thông dụng.
- App mang tên Zonkey.

## Ngoài phạm vi

- macOS, Linux, Android, firmware Pico, bản Windows Minimal và Classic: không đụng tới.
- Không viết lại sang ngôn ngữ khác; giữ C++.
- Không thêm giao diện sửa từ điển trong cửa sổ cấu hình (sửa bằng Notepad).
- Không tự đoán tiếng Anh bằng luật mới; chỉ dựa vào từ điển.

## Điều phải tránh

- Làm hỏng cách bỏ dấu tiếng Việt đang chạy đúng cho những từ không có trong từ điển.

## Các cách đã cân nhắc

- **A. Trả lại từ gốc khi kết thúc từ (đã chọn).** Khi nhấn Space, Enter, Tab hoặc
  dấu câu, tra chuỗi phím gốc trong từ điển; có thì thay bằng chữ đã gõ. Thay đổi nhỏ,
  engine đã giữ sẵn phím gốc. Đổi lại: chữ có dấu thoáng hiện trước khi nhấn Space.
- **B. Nhận ngay trong lúc gõ.** Mượt hơn về mắt nhìn nhưng phải chen vào giữa luồng
  bỏ dấu, là phần dễ vỡ nhất và chưa có test. Để dành, nâng cấp sau nếu cần.
- **C. Chỉ thêm luật đoán tiếng Anh.** Loại: không phân biệt được `test` với `tét`.

## Thiết kế

**Từ điển.** File `zonkey-dict.txt` đặt cạnh `zonkey.exe`. UTF-8, mỗi dòng một từ,
dòng bắt đầu bằng `#` là ghi chú, dòng trống bỏ qua. Nạp một lần khi app khởi động;
sửa file xong thì khởi động lại app. Không có file thì tính năng tắt, app chạy như cũ.

**Từ điển riêng.** (Bổ sung sau khi duyệt, ngày 2026-11-18.) Nếu có file
`zonkey-dict-user.txt` cạnh `zonkey.exe`, các từ trong đó được cộng thêm vào danh sách.
File này không nằm trong repo và không bị bản build ghi đè, dành cho tên riêng, tên
máy, tên công ty của người dùng.

**Luật tra.** So chuỗi phím gốc của từ đang gõ với từ điển, không phân biệt hoa thường.
Khớp thì xuất đúng chữ người dùng đã gõ (giữ nguyên hoa thường: `Test`, `TEST`).

**Từ điển thắng.** (Người dùng quyết định.) Nếu một từ trong từ điển trùng phím với
một từ tiếng Việt, từ điển luôn thắng: có `host` thì gõ các phím `h-o-s-t` luôn ra
`host`, không ra `hót`. Hệ quả: có `max` trong từ điển thì không gõ được `mã` bằng
phím `m-a-x`; muốn gõ lại được thì xoá dòng đó khỏi file.

Phép so dựa trên phím đã gõ, không dựa trên chữ hiện ra (lựa chọn của người viết
thiết kế): gõ `h-o-t-s` vẫn ra `hót`, vì chuỗi phím đó không có trong từ điển.

**Thứ tự ưu tiên khi kết thúc từ.** Gõ tắt (macro) trước, rồi từ điển, rồi tự khôi
phục tiếng Anh sẵn có.

**Engine (`src/core`).** Thêm một điểm móc tra từ điển giống `OnMacroLookup` hiện có:
nhận chuỗi phím gốc, trả về có/không. Gọi ở hai chỗ kết thúc từ trong `OnKeyDown`
(nhánh Space/Enter/Tab và nhánh ký tự không phải chữ). Khớp thì gọi `FallbackToRaw()`
sẵn có. Không đổi luồng bỏ dấu.

**App Zonkey (`src/platform/windows/full`).** Nạp file từ điển lúc khởi động và gắn
hàm tra vào engine. Đổi tên: target `cayy` thành `zonkey` (ra `zonkey.exe`), chữ trên
khay và hộp thoại, tên file cấu hình `zonkey.dat`, tên khoá tự khởi động. Bỏ mục
"Cập nhật cayy" trong menu khay, vì nó tải bản gốc từ `tctvn/cay` về đè lên Zonkey.

**File từ điển kèm sẵn.** Các từ IT thông dụng, gồm cả những từ trùng phím với tiếng
Việt mà người dùng đã nêu (`max`, `of`, `if`, `now`, `see`, `test`, `host`).

**Giấy phép.** Cay là GPL-3.0; Zonkey giữ GPL-3.0, mở mã nguồn, ghi nguồn gốc từ Cay.

## Kiểm thử

Một chương trình test nhỏ cho lõi (chưa có test nào hiện nay): đưa phím vào engine,
so chữ trên màn hình. Tối thiểu: câu ví dụ ở trên; từ trong từ điển kết thúc bằng Space
và bằng dấu câu; hoa thường; từ không có trong từ điển vẫn bỏ dấu như cũ; từ trùng
phím (`host`) ra từ điển.

## Để người thực hiện quyết định

- Cấu trúc dữ liệu lưu từ điển trong bộ nhớ.
- Cách chạy test (target CMake riêng hay lệnh build rời).
- Danh sách từ cụ thể trong file kèm sẵn.
