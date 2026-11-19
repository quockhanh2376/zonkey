# Zonkey: tự sửa lỗi gõ tiếng Anh

Ngày: 2026-11-19. Trạng thái: anh Zon đã chốt trong trò chuyện (chỉ tiếng Anh, sửa ở mọi nơi).

## Mục đích

Gõ sai một chữ trong từ tiếng Anh (`conect`) thì khi nhấn Space Zonkey tự sửa thành `connect`.

## Phạm vi

- Chỉ tiếng Anh. Sửa chính tả tiếng Việt để sau.
- Áp dụng ở mọi ứng dụng, trừ ứng dụng/tiêu đề ngoại trừ (Zonkey vốn không xử lý phím ở đó).
- Có ô tích bật/tắt trong Cấu hình, mặc định bật.

## Điều phải tránh

- Sửa nhầm tên biến, lệnh, viết tắt, tên riêng, hay chữ tiếng Việt không dấu.

## Cách làm

- **Khi nào sửa:** lúc từ kết thúc bằng Space, Enter, Tab hoặc dấu câu, sau khi từ điển và tự khôi phục
  đã chạy, nếu chữ trên màn hình là chữ cái ASCII thuần (không dấu tiếng Việt).
- **Không sửa nếu:** dưới 4 chữ cái; có chữ hoa ngoài chữ đầu (`camelCase`, `HTML`); có trong từ điển
  gõ kỹ thuật hoặc từ điển riêng; có trong danh sách từ tiếng Anh; là âm tiết tiếng Việt hợp lệ
  (`trong`, `theo`, `thanh`).
- **Sửa thành gì:** từ tiếng Anh cách đúng một lỗi gõ (thiếu, thừa, nhầm một chữ, hoặc đảo hai chữ
  cạnh nhau). Chỉ sửa khi có đúng một ứng viên; nhiều ứng viên thì ưu tiên từ thông dụng hơn, vẫn hoà
  thì để nguyên.
- **Hoa thường:** chữ đầu viết hoa thì từ sửa cũng viết hoa chữ đầu.
- **Hoàn tác:** nhấn Backspace ngay sau Space đã kích hoạt sửa thì trả lại đúng chữ đã gõ (bỏ dấu cách).
- **Danh sách từ:** SCOWL (giấy phép cho dùng, sửa, phân phối tự do), cỡ 50 kiểu Mỹ, nhúng vào
  `zonkey.exe`. Từ thuộc cỡ nhỏ hơn được coi là thông dụng hơn khi phân xử ứng viên.

## Kiểm thử

Test tự động cho bộ sửa (các kiểu lỗi, các trường hợp không sửa) và cho engine (sửa khi Space,
hoàn tác bằng Backspace, không đụng tiếng Việt). Đo trên một bộ lỗi gõ thật và một bộ chữ đúng
(từ điển kỹ thuật, câu song ngữ) để biết tỉ lệ sửa đúng và sửa nhầm.

## Kết quả đo (bản 1.0.10)

- 50 lỗi gõ thật: sửa đúng 37, để nguyên 8 (nhiều ứng viên ngang nhau như `wich`, `wether`, hoặc cách 2 lỗi
  như `tommorow`), 5 từ bị bộ gõ tiếng Việt biến thành chữ có dấu trước khi tới bước sửa (`thier` → thiẻ).
- 161 chữ đúng (lệnh, phần mềm, viết tắt, tên người Việt): bản đầu sửa nhầm 15; sau khi siết luật (không
  đụng chữ đầu, không thêm chữ vào cuối, chỉ từ từ 5 chữ) và thêm vài từ IT vào từ điển: 0 chữ bị sửa nhầm.
- 15 câu song ngữ mẫu vẫn đúng; từ tiếng Anh ngoài từ điển 101/104 (thêm `retro` vào từ điển sau khi bị sửa thành `retry`).

Luật thay chữ chỉ nhận phím cạnh nhau trên QWERTY hoặc nguyên âm thay nguyên âm (loại recieve → relieve).
