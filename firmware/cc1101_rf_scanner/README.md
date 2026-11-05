# CC1101 RF scanner cho ESP32-S3

Firmware độc lập, chỉ thu, lấy ý tưởng chức năng scan RF của Bruce nhưng không
phụ thuộc Bruce. Mỗi vòng quét tìm điểm có RSSI mạnh nhất trong dải
433,05–434,79 MHz rồi xuất CSV qua Serial.

## Đấu dây

| CC1101 | ESP32-S3 |
|---|---:|
| GND | GND |
| VCC | 3V3 |
| GDO0 | GPIO 6 |
| CSN | GPIO 5 |
| SCK | GPIO 15 |
| MOSI | GPIO 7 |
| MISO | GPIO 16 |
| GDO2 | GPIO 17 |

CC1101 chỉ dùng nguồn 3,3 V. Không cấp 5 V vào VCC hoặc chân tín hiệu.

## Chuẩn bị

1. Cài thư viện [SmartRC-CC1101-Driver-Lib](https://github.com/LSatan/SmartRC-CC1101-Driver-Lib)
   trong Arduino IDE.
2. Chọn đúng bo ESP32-S3 và nạp `cc1101_rf_scanner.ino`.
3. Mở Serial Monitor ở 115200 baud.

Nếu chương trình báo `CC1101 not found`, chạy bài `cc1101_spi_test` và kiểm tra
nguồn, GND, CSN, SCK, MOSI, MISO trước. GDO0/GDO2 không quyết định phép đọc
RSSI nhưng vẫn giữ cùng sơ đồ dây với các bài test khác.

## Kết quả

Ví dụ:

```text
sweep,peak_mhz,peak_rssi_dbm,status
1,433.670,-96,quiet
2,433.920,-43,SIGNAL
```

- `peak_mhz`: tần số có RSSI lớn nhất trong vòng quét.
- `peak_rssi_dbm`: giá trị càng ít âm thì tín hiệu càng mạnh.
- `SIGNAL`: peak đạt ít nhất `-75 dBm`; đây là ngưỡng tham khảo, không phải kết
  luận rằng gói tin thuộc SmartKey.

Để kiểm tra FOB Winner X, ghi mức nền trước rồi bấm nút FOB hoặc thao tác núm
khóa xe khi FOB ở gần. Tín hiệu hợp lệ phải tạo peak lặp lại và cao hơn nền rõ
rệt. Một vòng quét mất khoảng 0,35 giây; burst quá ngắn có thể bị bỏ lỡ, nên lặp
lại thao tác vài lần. Bài `cc1101_rssi_test` tại 433,92 MHz vẫn phù hợp hơn khi
cần bắt burst rất ngắn sau khi đã biết tần số.

## Tùy chỉnh tối thiểu

Các giá trị nằm ở đầu sketch:

- `SCAN_START_KHZ`, `SCAN_STOP_KHZ`: giới hạn quét.
- `SCAN_STEP_KHZ`: bước quét; bước nhỏ chính xác hơn nhưng chậm hơn.
- `SIGNAL_THRESHOLD_DBM`: ngưỡng báo tín hiệu.

Giới hạn mặc định cố ý nằm trong băng 433 MHz. Module/anten 433 MHz không phù
hợp để kết luận về tín hiệu 315, 868 hoặc 915 MHz.

Firmware không thu 125 kHz, không đọc payload, không lưu mã, không phát lại và
không gây nhiễu. Nó chỉ đo RSSI UHF để xác nhận có hoạt động RF và ước lượng tần
số mạnh nhất.
