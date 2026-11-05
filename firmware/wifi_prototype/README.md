# Wi-Fi prototype — ESP32 DevKit WROOM

Mở `wifi_prototype.ino` bằng Arduino IDE. Chọn **ESP32 Dev Module**, core
**esp32 by Espressif Systems 3.3.11** và partition **Huge APP (3MB No OTA)**
(board cần flash 4 MB). Cài thư viện **RF24 by TMRh20**. Wi-Fi và HTTPS có sẵn
trong ESP32 core. Chương trình dùng Serial, chưa dùng TFT.

Đây là firmware riêng cho ESP32 DevKit WROOM theo trao đổi, **không phải firmware
cho ESP32-P4 hoặc ESP32-S3 trong sơ đồ KiCad hiện có**. ESP32 loại này chỉ quét
Wi-Fi 2.4 GHz. NRF24 không dùng để quét Wi-Fi.

## Nối một NRF24L01

| NRF24L01 | ESP32 DevKit |
|---|---|
| VCC | 3V3 |
| GND | GND |
| CE | GPIO22 |
| CSN/CS | GPIO27 |
| SCK | GPIO18 |
| MOSI | GPIO23 |
| MISO | GPIO19 |
| IRQ | Không nối |

NRF24L01 chỉ dùng 3,3 V. Đặt tụ 10–47 µF song song tụ 100 nF sát VCC–GND.
Module PA/LNA anten ngoài nên dùng nguồn 3,3 V riêng đủ dòng và nối chung GND.
Sketch kiểm tra module, cấu hình kênh 100/1 Mbps/PA_LOW rồi power-down; chưa có
TX/RX vì cần biết thiết bị đối tác, địa chỉ và dữ liệu cần truyền.

## Sử dụng

1. Nạp chương trình, mở Serial Monitor **115200**, chọn **Newline** hoặc **Both NL & CR**.
2. `s`: quét; danh sách gồm SSID, BSSID, RSSI, kênh, bảo mật.
3. `c`: nhập SSID chính xác khi được hỏi, sau đó mật khẩu; mạng mở gửi dòng trống.
   SSID ẩn cần nhập tên đã biết. Không hỗ trợ luồng Enterprise/EAP hoặc đăng nhập
   captive portal. Mạng có mật khẩu dùng ngưỡng bảo mật mặc định WPA2 trở lên;
   không hỗ trợ kết nối WEP/WPA đời cũ. Mật khẩu có khoảng trắng được giữ nguyên; không echo và không
   lưu thông tin kết nối mới vào NVS. Thông tin vẫn nằm trong RAM driver khi sử dụng.
4. `i`: xem thông tin mạng đang kết nối.
5. `t`: chạy speedtest khi cần; mỗi lần khoảng **5 MB dữ liệu + overhead**, kết nối
   tới Cloudflare, dịch vụ đó nhìn thấy IP công khai. Không chạy tự động/lặp nền.
6. `n`: kiểm tra NRF24L01 có phản hồi trên SPI; `d`: ngắt mạng; `h`: trợ giúp.
   Mỗi lệnh gửi một dòng, chờ xử lý xong rồi gửi tiếp.

## Ý nghĩa thông số

- `i`: SSID/BSSID, MAC ESP32, RSSI dBm, kênh/tần số, kênh phụ, độ rộng kênh AP
  công bố, cấu hình bandwidth của STA, cờ PHY b/g/n, auth/cipher, WPS, country,
  IP/subnet/gateway/DNS. Trường country tùy thông tin driver/AP cung cấp.
- **20/40 MHz** là độ rộng kênh, không phải tốc độ Internet; cấu hình STA không
  chứng minh tốc độ PHY thương lượng hay dung lượng khả dụng của mạng.
- Download **4 MB**, upload **1 MB**, năm HTTP latency probes. Kết quả Mbps là
  payload của một kết nối HTTPS; không phải Ookla và không tương đương máy tính.
- Thời gian đo bắt đầu sau khi mở kết nối và gửi request headers, bỏ DNS/TCP/TLS
  setup. Download gồm chờ response header và đọc body; upload gồm gửi body và
  nhận response. HTTP latency/jitter không phải ICMP ping/jitter hay packet loss.
- HTTPS xác minh hostname/chứng chỉ qua CA bundle của ESP32 core; cần NTP hoạt
  động. Không hạ xuống TLS không xác minh. HTTP khác 200, thiếu dữ liệu, mất mạng
  hoặc timeout trả FAILED. Timeout mỗi thao tác 5 s; deadline request 45 s,
  có thể vượt thêm một thao tác đang chặn. Lệnh Serial tạm chờ khi đo.
- Không thể lấy “tất cả spec”: API không cung cấp gói cước ISP, model router,
  toàn bộ cấu hình, danh sách thiết bị, noise/SNR hoặc tốc độ PHY tức thời.

Nguồn API: [Espressif Wi-Fi](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html),
[ESP-IDF Wi-Fi](https://docs.espressif.com/projects/esp-idf/en/release-v5.4/esp32/api-reference/network/esp_wifi.html),
[Cloudflare speedtest endpoints](https://github.com/cloudflare/speedtest).

Kiểm tra trên phần cứng: `n` nhận đúng NRF24L01, sau đó quét → kết nối
đúng/sai mật khẩu → `i` → `t`; ngắt Internet trong lúc đo phải báo FAILED.
Hai assert trong setup kiểm tra đổi bytes/ms sang Mbps và trường hợp thời gian bằng 0.

Đã biên dịch thành công với ESP32 core 3.3.11, `esp32:esp32:esp32:PartitionScheme=huge_app`:
flash 1.097.426 bytes, RAM tĩnh 51.708 bytes. Chưa nạp/chạy trên phần cứng;
assert sẽ chạy khi khởi động board.
