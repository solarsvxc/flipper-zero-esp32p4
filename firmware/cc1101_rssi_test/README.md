# Kiểm tra thu/phát SmartKey Honda Winner X

SmartKey Honda dùng hai chiều vô tuyến khác nhau:

- Xe phát yêu cầu bằng **LF 125 kHz/ASK**; chìa nhận tín hiệu này.
- Chìa trả lời bằng **UHF 433,92 MHz**; xe nhận câu trả lời.

CC1101 chỉ hỗ trợ phần UHF. Sketch này hiển thị đỉnh cường độ sóng tại
433,92 MHz để không bỏ lỡ gói ngắn. Nó không đọc payload, lưu mã nhận dạng,
giải mã hoặc phát/replay tín hiệu smartkey.

## Cách dùng

1. Đấu dây giống bài `cc1101_spi_test` và chắc chắn bài đó đã báo `PASS`.
2. Nạp `cc1101_rssi_test.ino`, mở **Serial Plotter** ở 115200 baud.
3. Để chìa xa xe và anten, ghi nhận mức nền `RSSI_peak_dBm` trong 10 giây.
4. Kiểm tra **chìa phát chủ động**: đưa chìa gần anten CC1101 rồi bấm nút trên
   chìa. Một đỉnh RSSI cao hơn nền rõ rệt xác nhận chìa đang phát UHF.
5. Kiểm tra **chìa nhận LF và phát đáp**: không bấm nút trên chìa, đặt chìa
   trong vùng hoạt động bình thường của xe, rồi nhấn/xoay núm khóa Winner X.
   Đỉnh RSSI xuất hiện cùng lúc xe nhận chìa xác nhận chuỗi xe phát LF -> chìa
   nhận LF -> chìa phát UHF -> xe nhận UHF đang hoạt động.

Giá trị ít âm hơn là tín hiệu mạnh hơn; ví dụ -45 dBm mạnh hơn -90 dBm.

433,92 MHz và 125 kHz là thông số của một hệ Honda 2R Smart System sản xuất tại
Việt Nam, nhưng chưa đủ để khẳng định mọi đời Winner X dùng đúng cùng module.
Kiểm tra mã part trên remote/SCU hoặc tài liệu dịch vụ trước khi kết luận lỗi.

CC1101 không thể phát hoặc thu 125 kHz, nên không thể tự thay xe để kiểm tra đầu
thu LF của chìa. Muốn đo trực tiếp chiều đó cần đầu dò/anten LF và thiết bị dịch
vụ phù hợp; không nối CC1101 vào mạch anten LF của xe.

Nguồn: [mô tả giao thức SmartKey hai chiều của Honda](https://global.honda/jp/tech/Smart_card_key_system/)
và [hồ sơ RF Honda Lock HLSS-5A](https://fcc.report/FCC-ID/MLBHLSS-5A/4621861.pdf).
