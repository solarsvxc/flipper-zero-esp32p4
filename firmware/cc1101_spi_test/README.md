# ESP32-S3 + CC1101: kiểm tra SPI và thanh ghi

Sketch kiểm tra ESP32-S3 có đọc được thanh ghi CC1101 qua SPI, sau đó đặt chip
vào chế độ thu tại 433,92 MHz và in trạng thái/RSSI thô. Sketch không phát RF và
không giải mã tín hiệu SmartKey.

Trước khi khởi tạo thư viện, sketch kiểm tra handshake MISO với timeout 20 ms.
Nhờ vậy dây MISO hoặc nguồn CC1101 lỗi sẽ báo `MISO stayed HIGH` thay vì làm
chương trình đứng lâu trong `radio.Init()`.

## Đấu dây

| Chân module CC1101 | Tín hiệu | ESP32-S3 |
|---:|---|---:|
| 1 | GND | GND |
| 2 | VCC | 3V3 |
| 3 | GDO0 (`GDO`) | GPIO6 |
| 4 | CSN | GPIO5 |
| 5 | SCK | GPIO15 |
| 6 | MOSI | GPIO7 |
| 7 | MISO | GPIO16 |
| 8 | GDO2 | GPIO17 |

CC1101 và các chân logic dùng 3,3 V. Chỉ cấp 5 V nếu đúng carrier của bạn có
regulator và chuyển mức logic được nhà sản xuất ghi rõ. Nên đặt tụ 100 nF và
10 uF sát VCC-GND của module.

## Nạp và kiểm tra

1. Trong Arduino IDE, cài board package **esp32 by Espressif Systems**.
2. Cài thư viện **SmartRC-CC1101-Driver-Lib** (sketch dùng API v3.0.2).
3. Mở `cc1101_spi_test.ino`, chọn đúng board ESP32-S3 và cổng USB.
4. Với cổng UART/USB bridge `COM22` hiện tại, để **USB CDC On Boot = Disabled**.
   Chỉ bật tùy chọn này khi dùng đúng cổng USB native của ESP32-S3.
5. Nạp sketch rồi mở Serial Monitor ở **115200 baud**.

Kết quả bình thường có dạng:

```text
PARTNUM   = 0x00
VERSION   = 0x14
PASS: CC1101 register reads are plausible.
MARCSTATE,RSSI_raw,RSSI_dBm,status
0x0D,0xA8,-118,RX
```

- `PARTNUM` của CC1101 thường là `0x00`.
- `VERSION` phụ thuộc revision hoặc chip tương thích; `0x00`/`0xFF` bị xem là
  lỗi giao tiếp.
- `MARCSTATE = 0x0D` nghĩa là chip thực sự ở RX.
- `RSSI_raw` phải thay đổi theo nhiễu/tín hiệu. Giá trị luôn `0x0E` tương ứng
  `-67 dBm`, đúng hiện tượng cần chẩn đoán trong log trước.

Nếu thấy `FAIL` hoặc `NOT_RX`, tắt nguồn trước khi sửa dây rồi kiểm tra VCC/GND,
MISO-MOSI, CSN và mối hàn. Nếu trạng thái là RX nhưng RSSI vẫn đứng nguyên khi
tháo anten hoặc đổi môi trường, thử module CC1101 khác và đo MISO bằng logic
analyzer.

Sau khi nhận `PASS`, dùng bài `../cc1101_rssi_test` để kiểm tra tín hiệu của
SmartKey mà không phát hoặc replay dữ liệu RF.

Lưu ý: pin map này là pin map thử nghiệm bạn cung cấp, không phải pin map CC1101
hiện có trong schematic KiCad của project.
