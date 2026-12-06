Zonkey — Bộ gõ tiếng Việt cho dân kỹ thuật (Windows 11)
Zonkey tích hợp từ điển gõ kỹ thuật: giúp bạn gõ một mạch câu tiếng Việt lẫn từ tiếng Anh/IT mà không phải tắt bật bộ gõ.

gõ:  hoom qua tooi mowis download 1 app tuwf google
ra:  hôm qua tôi mới download 1 app từ google
Cách hoạt động: Zonkey có sẵn hơn 1.000 từ IT (tên công ty, nền tảng, thuật ngữ) bên trong zonkey.exe. Từ nào có trong từ điển thì luôn hiện đúng như đã gõ. Từ được trả về dạng gốc khi bạn nhấn Space, Enter, Tab hoặc dấu câu.

Cài đặt: tải zonkey.zip ở trang Releases, giải nén ra một thư mục rồi chạy zonkey.exe. Lần chạy đầu Zonkey tạo shortcut trên Desktop. Cập nhật thì giải nén đè lên thư mục cũ.

Từ điển của bạn: chỉ có một file, zonkey-dict.txt cạnh zonkey.exe (Zonkey tự tạo ở lần chạy đầu; mở nhanh bằng menu khay "Mở từ điển"). Mỗi dòng một từ (chỉ chữ a-z) để thêm; ghi dấu trừ phía trước để bỏ một từ có sẵn, ví dụ -max. Dòng bắt đầu bằng # là ghi chú. Lưu lại rồi khởi động lại Zonkey. File này không bị ghi đè khi cập nhật.

Cặp chữ (xét chữ đứng trước): một dòng có hai chữ cách nhau một dấu cách, ví dụ "tuổi teen" hay "have been", nghĩa là từ sau luôn là tiếng Anh khi gõ ngay sau chữ trước: tuooir teen → tuổi teen, have been → have been, nhưng teen tuooir → tên tuổi, been nayf → bên này. Chỉ xét một chữ đứng trước, hai từ phải cách nhau đúng một dấu cách (hai dấu cách, dấu câu, Enter, Backspace hay đổi cửa sổ là bỏ). Chữ đã gõ trước đó không bị sửa lại. Có sẵn: tuổi teen, have/has/had been, it/this/that/there/what is, such/so/soon/well as. Bỏ một cặp có sẵn bằng dòng "- tuổi teen". Dấu * là mọi từ: "the *" nghĩa là mọi từ đứng sau "the" đều là tiếng Anh (the car, the queen); có sẵn cho the, your, his, her, their, our, this, these, those. Không có "my" vì tên người Việt hay có chữ My.

File mẫu: zonkey.zip có kèm zonkey-dict.example.txt hướng dẫn cách ghi từ điển. Zonkey không đọc file này; chép dòng cần dùng sang zonkey-dict.txt. Vì tên khác nhau nên giải nén đè khi cập nhật không ghi đè từ điển của bạn.

Chữ Việt vô nghĩa: một dòng chỉ có một chữ Việt có dấu, ví dụ "tến" hay "óp", nghĩa là gõ ra chữ đó thì Zonkey trả về đúng phím đã gõ khi nhấn Space hoặc dấu câu: teens → teens, ops → ops, or → or. Từ được giữ đúng như gõ, không bị tự sửa lỗi gõ. Có sẵn khoảng 40 chữ lấy từ các từ tiếng Anh phổ biến; gặp chữ vô nghĩa mới thì thêm một dòng, muốn giữ chữ Việt thì ghi "- óp".

Từ tiếng Anh gõ ra chữ không thể là tiếng Việt (sure → sủe, need → nêd, affair → afair) được trả về đúng chữ đã gõ khi nhấn Space hoặc dấu câu, dựa trên danh sách từ tiếng Anh nhúng sẵn. Nếu chữ hiện ra là một âm tiết tiếng Việt thật (best → bét, this → thí, air → ải) Zonkey giữ tiếng Việt; muốn từ nào luôn là tiếng Anh thì thêm vào zonkey-dict.txt.

Dấu câu (. , ; : ! ? ( ) " / - ...) cũng kết thúc từ như Space: từ điển, tự khôi phục và tự sửa lỗi gõ chạy trước khi dấu câu được gõ. Dấu nháy đơn (') là ngoại lệ vì có thể nằm trong từ: don't, couldn't, hasn't được giữ nguyên, không bị sửa thành could't.

Tự sửa lỗi gõ tiếng Anh: khi nhấn Space, từ tiếng Anh gõ sai một chữ được sửa (conect → connect, recieve → receive). Nhấn Backspace ngay sau đó để lấy lại chữ đã gõ. Chính tả Anh–Anh (colour, realise, theatre, travelled, judgement, learnt) và văn nói bỏ chữ g (comin, tryin) được giữ nguyên. Không sửa từ dưới 5 chữ, từ có chữ hoa ở giữa (camelCase, HTML), từ trong từ điển gõ kỹ thuật/từ điển của bạn, và chữ tiếng Việt không dấu. Gặp từ bị sửa nhầm thì thêm nó vào zonkey-dict.txt. Tắt/bật trong Cấu hình. Danh sách từ tiếng Anh: SCOWL (wordlist.aspell.net).

Từ điển luôn thắng: nếu một từ trong từ điển trùng phím với từ tiếng Việt (ví dụ max và mã, host và hót), Zonkey chọn từ trong từ điển. Muốn gõ lại từ tiếng Việt đó thì thêm dòng -max (hoặc -host...) vào zonkey-dict.txt.

Ứng dụng ngoại trừ: Zonkey để nguyên mọi phím (kể cả phím tắt bật/tắt) trong các ứng dụng này, để bộ gõ ở máy từ xa tự xử lý. Mặc định có sẵn mstsc.exe (Remote Desktop) và mRemoteNG.exe; thêm/xoá trong Cấu hình > Ứng dụng ngoại trừ.

Tab trình duyệt cần phím thật (console máy ảo): Zonkey cũng để nguyên phím khi tiêu đề cửa sổ có chứa một chuỗi trong mục [ExcludedTitles] của zonkey.dat; mặc định là "Console - VMware ESXi". Chuyển sang tab đó Zonkey tự về E, rời tab tự về V. Thêm chuỗi mới bằng cách ghi thêm dòng dưới [ExcludedTitles] rồi khởi động lại Zonkey.

Kiểm tra đúng bản build: số phiên bản kèm mã commit hiện ở góc trên cửa sổ Cấu hình và ở Properties > Details của zonkey.exe, ví dụ 1.0.11 (a1b2c3d). Chữ -dev nghĩa là build từ mã chưa commit. Trang Releases ghi SHA-256 của zonkey.zip và zonkey.exe; so với file trên máy bằng Get-FileHash zonkey.exe -Algorithm SHA256.

Chuyển sang máy mới: chép zonkey.dat (phím tắt, gõ tắt, ứng dụng ngoại trừ) và zonkey-dict.txt (từ điển của bạn) cạnh zonkey.exe sang máy mới trước khi chạy lần đầu.

Build: cmake -S . -B build -G "Visual Studio 17 2022" -A x64, rồi cmake --build build --config Release --target zonkey. Chạy test: ctest --test-dir build -C Release.

Ký số: khi SignPath duyệt xong, zonkey.exe trên trang Releases sẽ được ký số ngay trong GitHub Actions (xem tên người ký ở Properties > Digital Signatures). Free code signing provided by SignPath.io, certificate by SignPath Foundation. Chi tiết: CODE_SIGNING_POLICY.md.

Phạm vi
Zonkey hiện chỉ chạy trên Windows 11. Mã nguồn các nền tảng khác sẽ được phát triển và bổ sung từ điển gõ kỹ thuật trong các bản cập nhật sau.
