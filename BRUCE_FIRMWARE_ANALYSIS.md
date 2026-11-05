# Báo cáo phân tích toàn bộ Bruce firmware

## 1. Phạm vi, phiên bản và cách đọc

- **Repository:** https://github.com/BruceDevices/firmware
- **Ngày phân tích:** 05/11/2026, múi giờ Asia/Saigon.
- **Commit:** `a59213f3ec6cd302fa32c2042b2700c9c24d991a`.
- **Đối chiếu phiên bản:** HEAD từ remote trùng commit của checkout được đọc.
- **Phạm vi:** mã nguồn, cấu hình build, thư viện nằm trong repo, tài nguyên WebUI, workflow CI và tài liệu phần cứng nằm trong repo này.
- **Ngoài phạm vi:** dự án KiCad của người dùng, firmware thử CC1101 đã viết riêng, tài liệu wiki ngoài repo, mã nguồn của dependency chỉ được tham chiếu bằng URL.

Báo cáo thay thế bản phân tích hẹp ESP32-S3/CC1101 trước đây. Không dùng kết quả thử phần cứng của dự án riêng để chứng minh Bruce hoạt động.

Ba mức bằng chứng được sử dụng:

1. **Quan sát trực tiếp:** đọc được trong code, cấu hình hoặc schematic.
2. **Tuyên bố của repo:** README mô tả tính năng hoặc kết quả kiểm thử; báo cáo không tự xác nhận lại bằng phần cứng.
3. **Nhận định kỹ thuật:** suy luận từ thiết kế và luồng code; được phân biệt với lỗi đã xác định.

Phân tích này là khảo sát kiến trúc có kiểm tra các đường xử lý quan trọng, không phải kiểm toán từng dòng của toàn bộ repo. Tất cả liên kết mã nguồn bên dưới cố định theo commit, không trỏ vào nhánh có thể thay đổi.

## 2. Kết luận tổng quan

Bruce là firmware công cụ đa chức năng cho các bo ESP32. Một chương trình tích hợp giao diện tại thiết bị, WebUI, Serial CLI, JavaScript và nhiều module ngoại vi.

Thiết kế phù hợp nhất với mô hình **firmware nguyên khối có module**, kết hợp:

- Cấu hình phần cứng lúc build bằng environment, macro và board manifest.
- Lớp thích nghi phần cứng cho màn hình, bus và thao tác riêng từng bo.
- Các dịch vụ dùng chung cho menu, lưu trữ, cấu hình, nguồn và CLI.
- Module chức năng gọi trực tiếp dịch vụ chung và driver.
- FreeRTOS xử lý input, Serial, interpreter và một số tác vụ mạng.
- Giao diện và các module cùng sử dụng nhiều biến trạng thái toàn cục.

Đây không phải hệ điều hành có tiến trình cách ly. Các module C++ được liên kết chung vào firmware. JavaScript là đường mở rộng lúc chạy, nhưng không có bằng chứng về cơ chế phân quyền theo từng script.

Điểm mạnh là độ phủ phần cứng, tái sử dụng bus, nhiều giao diện điều khiển và xử lý RF bằng phần cứng RMT. Điểm yếu là coupling giữa module, cấu hình phụ thuộc board, dependency chưa khóa đồng nhất và kiểm thử tự động chủ yếu mới ở mức build.

Nguồn: [điểm vào hệ thống][S02], [menu chính][S03], [cấu hình build][S01], [interpreter][S14].

## 3. Quy mô và bản đồ repository

Số liệu đếm từ checkout, chỉ tính file được Git quản lý:

| Chỉ số | Giá trị | Ý nghĩa |
|---|---:|---|
| Tổng file | 1.256 | Gồm mã nguồn, thư viện, tài nguyên và tài liệu |
| File C/C++ và header | 784 | Đuôi `.c`, `.cpp`, `.h`, `.hpp`; có cả thư viện vendored |
| Nhóm trong `src/modules` | 16 | Không đồng nghĩa 16 menu |
| Khai báo `[env:...]` trong `boards` | 70 | Gồm biến thể cùng phần cứng và profile đặc biệt |
| Thư mục trực tiếp dưới `boards`, bỏ `_boards_json` | 33 | Có thư mục template và pinouts; không phải số bo vật lý |
| File C/C++ trong nhóm RF | 38 | Gồm codec, preset và các công cụ RF |
| File C/C++ trong interpreter | 55 | Gồm engine glue và binding API |
| PDF schematic tìm thấy | 2 | Smoochie V2 và Pirata StickCPlus |

Cấu trúc thực tế:

```text
firmware/
├── platformio.ini                 Build chung, dependency, script hook
├── boards/
│   ├── _boards_json/              MCU, flash, variant, upload/debug
│   ├── <board>/*.ini              Environment và build flag
│   ├── <board>/pins_arduino.h     Pin và khả năng phần cứng
│   └── <board>/interface.cpp      Khởi tạo, input, nguồn, độ sáng
├── include/                      Hợp đồng và kiểu dùng chung
│   ├── globals.h
│   ├── interface.h
│   ├── MenuItemInterface.h
│   ├── VectorDisplay.h
│   └── tftLogger.h
├── src/
│   ├── main.cpp                  Khởi động, task nền, vòng menu
│   ├── core/                     Bus, cấu hình, lưu trữ, UI, mạng
│   │   ├── menu_items/
│   │   ├── serial_commands/
│   │   ├── connect/
│   │   └── wifi/
│   └── modules/                  Chức năng và giao thức
├── lib/                          HAL và thư viện nằm sẵn trong repo
├── embedded_resources/
│   └── web_interface/            HTML, CSS, JavaScript nguồn
├── sd_files/                     Nội dung/tệp mẫu cho SD
├── pcbs/                         Schematic, BOM, Gerber, tài nguyên cơ khí
├── media/                        Hình ảnh và nội dung minh họa
├── tools/                        Công cụ hỗ trợ
├── docker/                       Môi trường build
├── .github/workflows/            Build PR, nhiều environment, release
├── custom_*.csv                  Partition flash
└── *.py                          Tiền xử lý, vá dependency, đóng gói
```

`LAYOUT.md` chưa phản ánh hoàn toàn checkout: còn nêu `html/` và `test/`, trong khi tài nguyên web hiện nằm ở `embedded_resources/web_interface/`. Vì vậy, không dùng riêng cây thư mục trong tài liệu này để tìm code. [S28]

## 4. Công nghệ và vai trò

### 4.1. Nền tảng firmware

| Công nghệ | Vai trò thực tế trong repo |
|---|---|
| C/C++ | Điều khiển phần cứng, thuật toán, UI, dịch vụ hệ thống |
| Arduino framework cho ESP32 | API GPIO, SPI, Wire, Serial, Wi-Fi, filesystem |
| ESP-IDF API | RMT, heap capabilities, Wi-Fi mức thấp, driver và FreeRTOS |
| PlatformIO / SCons | Resolve dependency, build theo bo, chạy script tiền/hậu xử lý |
| Python | Vá framework/dependency, sinh header, gzip WebUI, ghép binary |
| FreeRTOS | Task, queue, mutex, critical section và điều phối |
| HTML/CSS/JavaScript | WebUI chạy trong trình duyệt |
| mquickjs | Chạy script trên ESP32, khác JavaScript của WebUI |
| GitHub Actions / Docker | Build matrix và môi trường build tái sử dụng |

Cấu hình chung trỏ tới pioarduino `55.03.39`, đồng thời thay gói framework libraries bằng artifact từ fork `bmorcelli/esp32-arduino-lib-builder`. Comment ghi Arduino 3.3.9 cho platform và 3.3.10 cho gói libraries tùy biến có exFAT. Không nên mô tả build này đơn giản là “Arduino ESP32 stock 3.3.x”. [S01]

Các họ MCU xuất hiện trong matrix CI gồm ESP32, ESP32-S3, ESP32-C5 và ESP32-C6. Khả năng radio/USB phụ thuộc MCU và bo. Ví dụ, có hỗ trợ Wi-Fi 5 GHz trong định hướng C5 không có nghĩa mọi thiết bị chạy Bruce đều hỗ trợ 5 GHz. [S25][S40]

### 4.2. Các dependency chính

| Nhóm | Dependency/driver | Công dụng |
|---|---|---|
| Màn hình | TFT_eSPI vendored, LovyanGFX, M5GFX, Arduino_GFX | Backend vẽ theo bo |
| NFC | PN532 fork, MFRC522v2 fork, ST25R3916/RFAL fork | Đọc/ghi và các chế độ phụ thuộc chip |
| Sub-GHz | SmartRC-CC1101 fork của bmorcelli | Truy cập và cấu hình CC1101 |
| 2,4 GHz ngoại vi | RF24 1.4.11 | nRF24 |
| LoRa | RadioLib `^7.4.0` | SX1276, SX1262 |
| BLE | NimBLE-Arduino 2.5 | Scan, GATT, HID và các module BLE |
| Web | ESPAsyncWebServer | HTTP server và upload |
| Cấu hình | ArduinoJson | Đọc/ghi JSON |
| Định vị/thời gian | TinyGPSPlus, NTPClient, ESP32Time, RTC vendored | GPS, NTP, đồng hồ |
| Âm thanh/ảnh | ESP8266Audio, ESP8266SAM, FFT, JPEGDecoder, AnimatedGIF, PNGdec | Audio, FFT, hình ảnh |
| LED | FastLED `^3.10.3` | RGB LED |
| Script | BruceDevices/mquickjs `#0.0.6` | Interpreter |
| Nguồn/I/O | XPowersLib theo board, AW9523, PCA9555, BQ27220 | PMIC, expander, pin |

Không phải mọi dependency đều được sử dụng trong mọi binary. Profile light, profile 4 MB và macro có thể loại bớt chức năng. Một số dependency gắn version/commit; số khác trỏ nhánh Git hoặc dùng range. [S01][S27]

### 4.3. Kỹ thuật tối ưu

- `-Os`, LTO, function/data sections và linker garbage collection giảm kích thước binary.
- `-Werror=odr` bắt vi phạm One Definition Rule trong LTO.
- WebUI được gzip và nhúng thành header để giảm flash và phụ thuộc filesystem.
- `options.reserve(20)` hạn chế cấp phát lại ở menu.
- Interpreter ưu tiên PSRAM khi có.
- `radio_mem.h` kiểm tra **khối DMA liên tục lớn nhất**, không chỉ tổng heap trống.
- RMT tạo/đo xung bằng ngoại vi thay vì để tác vụ UI tự canh thời gian.
- Profile light giảm tập tính năng và protocol để đáp ứng flash hạn chế.

Ngưỡng DMA cho Wi-Fi/BLE trong helper là 15 KiB. Nếu thiếu bộ nhớ cho BLE, code có thể ngắt Wi-Fi rồi kiểm tra lại. Đây là đánh đổi khả năng chạy đồng thời, không phải bộ quản lý tài nguyên hoàn toàn trong suốt. [S01][S02][S13]

## 5. Thiết kế hệ thống

### 5.1. Sơ đồ khối

```mermaid
flowchart TB
    User["Người dùng"] --> Local["Nút / encoder / bàn phím / touch"]
    User --> Browser["WebUI trình duyệt"]
    User --> Serial["Serial CLI"]
    Local --> Input["Task input + trạng thái điều hướng"]
    Input --> Menu["MainMenu + Option + callback"]
    Browser --> HTTP["HTTP server"]
    HTTP --> Queue["Queue lệnh"]
    Serial --> CLI["SerialCli"]
    Queue --> CLI
    Menu --> Modules["Module chức năng"]
    CLI --> Modules
    Scripts["JavaScript trong mquickjs"] --> Bindings["Binding C++"]
    Bindings --> Modules
    Modules --> Core["Cấu hình / filesystem / nguồn / display"]
    Modules --> HAL["Bus HAL + driver"]
    Core --> HAL
    HAL --> Hardware["ESP32 + thiết bị ngoại vi"]
```

Sơ đồ biểu diễn quan hệ chính, không phải mọi lời gọi. Nhiều module gọi trực tiếp `tft`, `bruceConfig`, `bruceConfigPins` và driver toàn cục. Do đó, ranh giới layer mang tính tổ chức code hơn là cách ly cứng. [S02][S03][S04][S05][S12]

### 5.2. Trình tự khởi động

1. Khởi tạo Serial và PSRAM, in tình trạng heap.
2. Đặt trạng thái ban đầu và gọi `setup_gpio()`.
3. Hook board `_setup_gpio()` khởi tạo phần cứng đặc thù; chuẩn bị expander và CC1101 bus.
4. Khởi tạo màn hình thật hoặc backend headless.
5. Gọi `_pre_storage_gpio()`, mount filesystem và đọc cấu hình.
6. Áp dụng màn hình, đồng hồ, LED.
7. Chạy `_post_setup_gpio()` và áp dụng lại độ sáng.
8. Tạo task input; thêm task encoder khi bo có encoder.
9. Chạy boot animation, âm thanh hoặc Wi-Fi startup tùy cấu hình.
10. Tạo task xử lý Serial.
11. Chạy ứng dụng startup nếu đã chọn.
12. Vào vòng menu chính.

**Chi tiết quan trọng:** phần khởi tạo GPIO đầu tiên xảy ra trước khi đọc cấu hình lưu. Một driver được khởi tạo sớm có thể bắt đầu bằng pin mặc định của build; đường khởi tạo chức năng sau đó phải cập nhật cấu hình phù hợp. Không nên giả định pin từ SD đã có ngay lúc reset. [S02]

```mermaid
flowchart LR
    Boot["Serial + PSRAM"] --> Board["GPIO board"]
    Board --> Display["Display ban đầu"]
    Display --> Storage["Mount storage"]
    Storage --> Config["Đọc cấu hình"]
    Config --> Services["Clock / LED / post-setup"]
    Services --> Tasks["Input / Serial / encoder"]
    Tasks --> Startup["Startup app"]
    Startup --> Menu["Main menu"]
```

### 5.3. Đồng thời và quyền sở hữu dữ liệu

| Thành phần | Cách chạy | Điểm cần hiểu |
|---|---|---|
| Menu/module tương tác | Chủ yếu trong luồng điều khiển UI | Nhiều hàm tự giữ vòng lặp tới khi thoát |
| Input | Task riêng, delay khoảng 10 ms | Cập nhật các cờ toàn cục |
| Encoder | Task riêng, khoảng 4 ms, priority 3 | Tách khỏi tải render |
| Serial | Task riêng, queue lệnh và phản hồi | Có thể hoạt động khi WebUI đang chạy |
| JavaScript | Task interpreter riêng | Đồng bộ trạng thái với vòng UI |
| RF RX | Callback RMT và queue từ ISR | Xử lý frame bên ngoài ISR |
| Wi-Fi/BLE/HTTP | Stack và callback nền | Chia sẻ RAM, bus và trạng thái với ứng dụng |

Các cờ `volatile bool` như `SelPress`, `EscPress`, `AnyKeyPress` bảo đảm compiler đọc lại biến, nhưng không thay thế giao thức đồng bộ. Không thể suy ra toàn bộ code thread-safe chỉ vì có FreeRTOS hoặc `volatile`. [S02][S12][S18]

## 6. Thiết kế phần cứng và sơ đồ kết nối

### 6.1. Không có một pin map chung

Một cấu hình board hình thành từ bốn nguồn:

1. Board JSON: MCU, flash, variant, tùy chọn USB/debug.
2. Board INI: dependency, build flag, source filter và partition.
3. `pins_arduino.h`: pin và các macro như `HAS_SCREEN`, `USE_CC1101_VIA_SPI`.
4. `/brucePins.conf`: các giá trị người dùng có thể ghi đè lúc chạy.

`BruceConfigPins` biểu diễn SPI bằng `sck/miso/mosi/cs/io0/io2`, I2C bằng `sda/scl`, UART bằng `rx/tx`. `io0` có ý nghĩa theo ngoại vi: GDO0 của CC1101, CE của nRF24 hoặc IRQ của thiết bị khác. File pin lưu các mục theo địa chỉ MAC để phân biệt thiết bị. [S06][S07]

### 6.2. Kết nối logic theo bus

```mermaid
flowchart LR
    MCU["ESP32"] --> SPI["SPI: SCK / MOSI / MISO"]
    SPI --> TFT["TFT + CS riêng"]
    SPI --> SD["microSD + CS riêng"]
    SPI --> CC["CC1101 + CSN riêng"]
    SPI --> NRF["nRF24 + CSN riêng"]
    SPI --> NFC["NFC SPI nếu chọn"]
    SPI --> ETH["W5500 nếu chọn"]
    SPI --> LORA["LoRa nếu chọn"]
    MCU --- I2C["I2C: SDA / SCL"]
    I2C --- Power["PMIC / fuel gauge / RTC"]
    I2C --- IO["GPIO expander"]
    I2C --- NF2["NFC I2C nếu chọn"]
    MCU --- UART["UART: GPS / bridge ngoại vi"]
    MCU --- Timing["GPIO / RMT: GDO0 / IR"]
    MCU --- Audio["I2S hoặc PDM theo board"]
```

Đây là sơ đồ tổng quát của các khả năng trong repo. Không có nghĩa mọi thiết bị có thể gắn đồng thời trên một bus hay một header. Pin nguồn, chân enable, IRQ và CS phải kiểm tra theo profile cụ thể. [S05][S06][S09][S10]

### 6.3. ESP-General: CC1101 mặc định

| CC1101 | ESP32-S3 GPIO | Trạng thái trong INI |
|---|---:|---|
| GDO0 | 9 | Bật |
| CSN | 10 | Bật |
| MOSI | 11 | Bật |
| SCK | 12 | Bật |
| MISO | 13 | Bật |
| GDO2 | 14 | Dòng tùy chọn đang comment |

Đây là pin trong **repo Bruce**, không phải pin của dự án bên ngoài.

Profile base dùng partition 8 MB; profile PSRAM thêm `qio_opi` và `BOARD_HAS_PSRAM`. Các dòng chuyển sang flash/partition 16 MB trong INI đang comment. Vì vậy, tên/comment N16R8 không chứng minh profile đã tận dụng 16 MB flash.

`ESP-General/interface.cpp` đặt startup app mặc định thành WebUI và để nhiều hook nút/nguồn trống. Cấu hình lưu có thể ảnh hưởng startup app sau bước đọc filesystem. [S08]

### 6.4. RF Reaper: ví dụ tích hợp nhiều ngoại vi

Pin được lấy từ `boards/reaper/pins_arduino.h`:

| Khối | Kết nối khai báo |
|---|---|
| SPI chung | SCK 17, MOSI 18, MISO 8 |
| CC1101 | CSN 9, GDO0 46 |
| nRF24 | CSN 13, CE 14 |
| TFT ST7789 | CS 7, DC 15, RST 16, BL 6; 170 × 320 |
| microSD | CS 3 |
| ST25R3916 | CS 11, IRQ 12 |
| I2C hệ thống/Grove | SDA 47, SCL 48 |
| UART | TX 43, RX 44 |
| RGB LED | GPIO45, 16 LED |
| Buzzer | GPIO10 trong INI |
| Nút | Select 0, Up 41, Down 40, Right 38, Left 39, Escape 21 |
| Expander AW9523 | GPS 5, rung 15, CC RX 9, CC TX 10, logo 0 |

Các số của expander là cổng của AW9523, **không phải GPIO ESP32**. Nguồn/chuyển RX-TX là phần của thiết kế board, không thể bỏ qua chỉ vì SPI đã nhận diện chip.

```mermaid
flowchart TB
    ESP["ESP32-S3 Reaper"] --- BUS["SCK17 / MOSI18 / MISO8"]
    BUS --- TFT["TFT: CS7"]
    BUS --- SD["SD: CS3"]
    BUS --- CC["CC1101: CS9, GDO0 46"]
    BUS --- NRF["nRF24: CS13, CE14"]
    BUS --- NFC["ST25R3916: CS11, IRQ12"]
    ESP --- I2C["SDA47 / SCL48"]
    I2C --- AW["AW9523"]
    I2C --- BQ["PMIC / fuel gauge"]
    AW --> Enable["GPS / rung / CC RX-TX / logo"]
```

Profile còn khai báo các chân LoRa tùy chọn. Một số chân trùng UART/header chức năng khác; đây là cấu hình khả năng, không phải chứng minh mọi ngoại vi sử dụng song song. [S09]

### 6.5. T-Embed CC1101: bus dùng chung và bộ chuyển đường RF

| Thành phần | Pin trong nhánh `T_EMBED_1101` |
|---|---|
| SPI | SCK 11, MOSI 9, MISO 10 |
| CC1101 | CSN 12, GDO0 3, GDO2 38 |
| RF switch | SW1 47, SW0 48 |
| TFT | CS 41, DC 16, RST 40, BL 21 |
| SD | CS 13 |
| I2C | SDA 8, SCL 18 |
| Encoder | A 4, B 5, nút 0 |
| IR | TX 2, RX 1 |
| nRF24 tùy chọn | CE 43, CSN 44 |
| W5500 tùy chọn | INT 43, CSN 44 |

nRF24 và W5500 ở profile này dùng chung các chân điều khiển 43/44; không thể xem chúng là hai cổng độc lập có thể sử dụng đồng thời mà không điều phối.

`setMHZ()` có logic đổi SW0/SW1 theo vùng tần số trên T-Embed. Đây là ví dụ thay đổi tần số cần tác động cả đường RF của board, không chỉ thanh ghi CC1101. [S10][S17]

### 6.6. Schematic thực sự có trong repo

**Smoochie V2:** PDF một trang khổ lớn, chia thành main board, top board, second board và bottom board. Đã đối chiếu toàn trang ở mức bố cục và các nhãn linh kiện bằng trích xuất text.

Các khối thể hiện:

- ESP32-S3-WROOM-1, nhãn N16R8 trong schematic.
- USB-C, phần bảo vệ USB, boot/reset và năm nút.
- BQ25896 quản lý sạc/nguồn.
- LDO cho MCU/TFT/SD và nhánh radio được ghi “3.4V OUTPUT”.
- TFT ST7789 1,9 inch, microSD.
- CC1101 module E07-433M20S có TXEN/RXEN.
- nRF24 module E01-2G4M27SX.
- AW9523, GPS, IR thu/phát, INMP441, buzzer, rung và dải WS2812.

Repo còn có BOM, pick-and-place, Gerber ZIP và case ZIP cho thiết kế này. Báo cáo xác nhận sự hiện diện; chưa kiểm tra từng dòng BOM, từng lớp Gerber hoặc khả năng sản xuất. Schematic này không được coi là schematic của Reaper. [S30]

**Pirata StickCPlus:** PDF một trang của board mở rộng, có switch nguồn và switch dữ liệu.

Pin CC1101 thể hiện trên sơ đồ: SCK G0, MOSI G26, MISO/GDO1 G25, CSN G33, GDO0 G32. nRF24 dùng lại nhóm SPI này, CE G32 và CSN G33. Switch lựa chọn nguồn/dữ liệu có vai trò tránh dùng các phần cứng trùng chân cùng lúc.

Sơ đồ này minh họa một hạn chế quan trọng: có cùng danh sách module không đồng nghĩa khả năng chạy đồng thời. [S31]

Hai PDF không thay thế việc kiểm tra netlist và board revision. Báo cáo không kết luận về RF matching, trở kháng anten, dòng tải hay EMC từ ảnh schematic.

## 7. HAL và quản lý bus

### 7.1. Board interface

`include/interface.h` định nghĩa hook cho khởi tạo, input, pin, độ sáng và nguồn. `main.cpp` cung cấp một số hàm weak; board triển khai để thay thế lúc link.

Ưu điểm là code module không phải biết toàn bộ PMIC hoặc nút của từng thiết bị. Hạn chế là hook rỗng vẫn có thể build thành công; build pass không chứng minh chức năng nguồn hoặc input đã được triển khai. [S02][S04]

### 7.2. SPI arbitration

`acquireSPIBus(sck, miso, mosi)` tìm bus theo thứ tự:

1. Kiểm tra pin không kết nối.
2. Nếu MOSI trùng TFT, dùng SPI instance của TFT.
3. Nếu MOSI trùng SD, dùng `sdcardSPI`.
4. Trường hợp còn lại, dùng `AUX_SPI`, đổi cấu hình khi pin thay đổi.

Thiết kế giảm việc nhiều driver cùng tạo controller trên một đường dây. Tuy nhiên, việc nhận diện bus TFT/SD dựa vào MOSI, không so sánh đủ bộ SCK/MISO/MOSI. Hai cấu hình sai chỉ trùng MOSI có thể chọn nhầm bus.

Đường SPI này không phải một mutex tổng quát bao quanh toàn bộ phiên dùng ngoại vi. Cần phối hợp với transaction và vòng đời driver; không mặc định an toàn khi nhiều module cùng truy cập. [S05]

### 7.3. I2C arbitration

- Phân biệt bus hệ thống và bus ngoại vi.
- Dùng Wire/Wire1 khi MCU cho phép.
- MCU chỉ có một controller phải chia sẻ hoặc đổi pin theo thời điểm.
- Có hook để board tự cung cấp bus.
- Với M5Unified, `M5SysWireAdapter` chuyển giao dịch qua bus M5 đang sở hữu.
- Có mutex cho đường M5 và cơ chế thử khôi phục bus khi SDA/SCL bị giữ LOW.

Đây là phần HAL có xử lý thực tế khá sâu: không chỉ đổi tên API, mà còn giải quyết quyền sở hữu controller và xung đột giữa thư viện. [S05]

## 8. Thiết kế giao diện và đường điều khiển

### 8.1. Menu tại thiết bị

`MainMenu` giữ danh sách đối tượng menu. Mỗi mục thực hiện hợp đồng `MenuItemInterface`. Menu con tạo các `Option` chứa label, callback/lambda và thông tin render.

`loopOptions()` thực hiện điều hướng và gọi callback. Danh sách `disabledMenus` chỉ ẩn menu lúc chạy; không tương đương loại module khỏi binary.

Thiết kế này dễ thêm mục menu. Đổi lại, callback thường gọi trực tiếp hàm module có vòng lặp riêng, nên UI và nghiệp vụ chưa tách hoàn toàn. [S03][S11]

### 8.2. Display HAL và headless

Bốn backend hiện diện: TFT_eSPI, Arduino_GFX, LovyanGFX, M5GFX. `lib/HAL/display/tft.h` chọn backend bằng macro, mặc định TFT_eSPI khi không chỉ định.

`tft_logger` và `VectorDisplay` hỗ trợ ghi lệnh vẽ/hiển thị từ xa. Trên thiết bị không có màn hình, `SerialDisplayClass` cung cấp bề mặt tương tự cho phần code UI.

WebUI lấy nội dung màn hình qua `/getscreen`, sau đó vẽ lên canvas. Mã `index.js` dùng `fetch()` và lịch polling; không nên mô tả đường này là truyền video hoặc tự giả định WebSocket. [S15][S16][S38]

### 8.3. Serial CLI và WebUI

`src/core/serial_commands/` chia handler theo nhóm: RF, RFID, Wi-Fi, IR, storage, settings, GPIO, crypto, interpreter và nhóm tiện ích.

`parseSerialCommand()` đẩy một `CmdPacket` vào queue. Packet chứa 512 byte; code sao chép tối đa 511 byte rồi kết thúc chuỗi. Lệnh dài hơn bị cắt, không có báo lỗi riêng trong hàm này.

Queue lệnh và phản hồi mỗi bên chứa hai phần tử. Chế độ chờ phản hồi dùng timeout 20 ms. Vì callback có thể chạy lâu hơn, “đưa vào queue thành công” và “tác vụ hoàn thành thành công” là hai trạng thái khác nhau.

WebUI kiểm tra session rồi chuyển lệnh thông thường qua cùng queue. Lệnh điều hướng là nhánh riêng, cập nhật cờ input. Việc dùng chung CLI giảm logic trùng lặp, nhưng không tự giải quyết mọi xung đột giữa UI và task lệnh. [S12][S16]

## 9. Thiết kế RF/Sub-GHz

### 9.1. Tách mặt điều khiển và mặt dữ liệu

CC1101 được điều khiển qua SPI. Xung sau giải điều chế đi qua GDO0 vào GPIO/RMT. Hai đường có nhiệm vụ khác nhau:

- SPI: tần số, băng thông, modulation, trạng thái và RSSI.
- GDO0/RMT: đo mức logic và thời gian xung.
- Preset: nhóm tham số cho radio.
- Decoder: nhận dạng chuỗi xung theo giao thức.
- Model `RfCodes`: dữ liệu dùng chung giữa thu, lưu, giao diện và các đường xử lý khác.

Vì vậy, đọc được RSSI không chứng minh decoder đã đọc được frame. Preset có FSK cũng không chứng minh mọi giao thức FSK đã có decoder. [S17][S18][S19]

### 9.2. Pipeline thu

```mermaid
flowchart LR
    Ant["Antena / front-end"] --> CC["CC1101 giải điều chế"]
    CC --> GDO["GDO0"]
    GDO --> RMT["RMT RX"]
    RMT --> IRQ["Callback ISR"]
    IRQ --> Q["Queue event"]
    Q --> Dur["Chuỗi duration có dấu"]
    Dur --> Filter["Lọc nhiễu / kiểm tra cạnh"]
    Filter --> Decode["Decoder + registry"]
    Decode --> Code["RfCodes"]
    Code --> UI["UI / CLI"]
    Code --> File["Tệp .sub"]
```

Trong `setup_rf_rx()`, RMT dùng tick 1 MHz, tức 1 µs; block phần cứng 64 symbol và `with_dma=false`. Đây không phải đường RX dùng DMA.

`RfRxSession` tạo queue, đăng ký callback, kích hoạt RX, lấy duration rồi arm lại. Các bộ lọc gồm thời gian xung tối thiểu, số cạnh tối thiểu và điều kiện khoảng ngắt frame. Đường module M5 RF có ISR GPIO và bộ lọc riêng.

Với CC1101, cấu hình capture đặt giới hạn tối thiểu 3 µs và khoảng idle tối đa 30 ms. Các giá trị này là thiết kế cụ thể của decoder hiện tại, không phải giới hạn chung của mọi giao thức RF. [S17][S18]

### 9.3. Protocol, preset và định dạng

Thư mục `src/modules/rf/protocols/` gom:

- `rf_protocol.h`: model protocol và preset.
- `rf_registry.*`: bảng tên và timing protocol.
- `rf_presets.*`: bảng cấu hình radio và alias.
- `rf_decoder.*`: thu và giải mã.
- `rf_encoder.*`: dựng timing/xung.
- `rf_legacy_migrate.*`: tương thích file cũ.
- `rf_keeloq.*`: xử lý riêng cho họ KeeLoq.

Registry có các họ như Princeton, NICE_FLO, Linear, Clemsa, Mastercode, CAME, Ansonic, GateTX, Holtek, Holtek_HT12, PhoenixV2 và RcSwitch. README ghi rõ một số giao thức timing-ambiguous, ví dụ Ansonic có thể được nhận dạng thành CAME.

Preset dùng tên trung lập và giữ alias `FuriHalSubGhzPreset...` để đọc định dạng `.sub`. RAW là chuỗi thời gian sau đường thu, không phải IQ thô từ SDR. Tuyên bố phát lại của repo không chứng minh hệ thống đích sẽ chấp nhận dữ liệu, cũng không chứng minh tái tạo được mọi waveform ngoài khả năng front-end. [S19]

### 9.4. Các chức năng scan không giống nhau

- **Scan/copy:** bắt frame, nhận dạng protocol khi có decoder, xử lý dữ liệu và giao diện.
- **RSSI Spectrum:** đo mức RSSI theo tần số hoặc theo thời gian.
- **Spectrogram/waterfall:** hiển thị mức thu theo tần số và thời gian.
- **Record RAW:** ghi các xung/duration.
- **`rf_scan()` dành cho CLI:** vòng quét tần số riêng, có lỗi logic được nêu ở mục 16.

Không nên lấy một hàm mang tên scan để đại diện toàn bộ subsystem. UI `RFScan()` và helper `rf_scan()` là hai đường khác nhau. [S20][S21]

### 9.5. Giới hạn đo lường

Spectrum từ CC1101 là quét tuần tự mức năng lượng trong bộ lọc kênh. Nó không đo đồng thời toàn dải như máy phân tích phổ hoặc SDR lấy IQ. Tín hiệu ngắn có thể bị bỏ lỡ khi radio đang ở tần số khác; tần số peak còn phụ thuộc băng thông, bước quét và thời gian dừng.

Đồ thị cố định trong `rf_spectrum.cpp` có delay 75 ms. Đây là chu kỳ của đường vẽ tương ứng, không phải bảo đảm mọi đường RF của Bruce đều lấy mẫu mỗi 75 ms. [S21]

## 10. Các phân hệ còn lại

| Phân hệ | Thiết kế/chức năng quan sát được | Phụ thuộc hoặc giới hạn |
|---|---|---|
| Wi-Fi | Kết nối, AP, scan, xử lý frame, công cụ mạng và thu dữ liệu | Wi-Fi tích hợp ESP32; chức năng phụ thuộc MCU |
| BLE và BLE API | NimBLE, scan, GATT, kết nối và HID | Chia sẻ RAM/radio; kiểm tra bộ nhớ trước khi bật |
| NFC/RFID | `RFIDInterface` thống nhất lifecycle, read/write/load/save/emulate | Driver có thể trả `NOT_IMPLEMENTED` |
| RFID 125 kHz | Module riêng `rfid125.*` | Không phải chế độ 125 kHz của CC1101 |
| nRF24 | RF24, quét hoạt động kênh 2,4 GHz | Spectrum dùng `testRPD()`, không phải RSSI dBm liên tục |
| LoRa | RadioLib, chọn SX1276/SX1262, cấu hình và chat | SPI cùng RESET/IRQ/BUSY theo loại radio |
| IR | Protocol và RAW qua thư viện IR | Cần phần thu/phát phù hợp board |
| Ethernet | W5500, chọn bus và dịch vụ mạng | Dùng pin/driver riêng; không mặc định có trên mọi bo |
| GPS | UART, TinyGPSPlus và workflow định vị | Phụ thuộc module GPS thực |
| FM | Driver Si4713 | Ngoại vi tùy chọn và điều kiện build |
| USB/BLE HID | Stack HID, layout bàn phím, bridge CH9329 ở một số cấu hình | Phụ thuộc USB native hoặc phần cứng bridge |
| ESP-NOW Connect | Khám phá peer, truyền file và lệnh | Peer trong code đặt `encrypt=false` |
| Others | Audio, QR, iButton, công cụ phụ trợ | Mỗi chức năng có dependency và macro riêng |
| JavaScript | Binding gọi API thiết bị | Không thay thế toàn bộ ứng dụng C++ |
| Pwnagotchi / reverseShell | Module chức năng mạng chuyên biệt | Được thống kê ở mức kiến trúc, không chạy trong phân tích |

Nguồn: [danh mục module][S32], [RFIDInterface][S22], [LoRa][S23], [nRF spectrum][S24], [Connect][S29], [dependency][S01].

Điểm khác biệt quan trọng của NFC là dùng interface đa hình: một menu có thể gọi các driver khác nhau. Tuy nhiên, cùng interface không có nghĩa cùng khả năng emulation hoặc cùng loại thẻ được hỗ trợ. README tổng quan còn có checkbox chưa cập nhật so với code driver; phải ưu tiên implementation cụ thể.

## 11. Interpreter và khả năng mở rộng

JavaScript trên thiết bị chạy qua mquickjs. `interpreter.cpp` thực hiện:

1. Chờ trạng thái điều phối với vòng UI.
2. Chọn vùng nhớ theo heap hoặc PSRAM khả dụng.
3. Cấp phát arena rồi tạo `JSContext`.
4. Cài global và binding.
5. Chạy script, xử lý timer và lỗi.
6. Dọn script/context, giải phóng bộ nhớ và kết thúc task.

Khi PSRAM đủ lớn, code chọn arena 256.000 hoặc 512.000 byte. Các nhánh khác dùng mức nhỏ hơn. Đây là chính sách của firmware, không phải toàn bộ PSRAM được dành cho interpreter.

Các file `*_js.cpp` chia binding theo display, GPIO, I2C, Serial, Wi-Fi, BLE, RF, NFC, storage, audio và menu. Khi thêm API phải cập nhật declaration/registration tương ứng, không chỉ tạo một hàm C++.

Header cho mquickjs được sinh trong quá trình build. Generator có yêu cầu môi trường host hỗ trợ định dạng 32-bit; CI cài multilib. Script có đường fallback sử dụng header sẵn khi thiếu compiler, nhưng điều đó không bảo đảm binding mới được phản ánh.

Về thiết kế, JavaScript cung cấp cách mở rộng hành vi mà không build lại mỗi script. Tuy nhiên, script gọi API filesystem và phần cứng trực tiếp; nên coi script là code có quyền trong thiết bị, không phải môi trường sandbox cho nội dung không tin cậy. [S14][S26]

## 12. Lưu trữ, cấu hình và dữ liệu

### 12.1. Hai nhóm cấu hình

| Tệp | Nội dung | Cách dùng |
|---|---|---|
| `/bruce.conf` | UI, Wi-Fi, WebUI, startup app, tùy chọn chung | JSON qua `BruceConfig` |
| `/brucePins.conf` | Pin, bus, module và các cấu hình phần cứng | JSON theo MAC qua `BruceConfigPins` |
| `.sub` | Dữ liệu RF, protocol, preset, timing | Model/loader/saver RF |
| Dữ liệu RFID, IR, script, ảnh/audio | Tài nguyên và dữ liệu từng module | SD hoặc filesystem nội bộ |

`getFsStorage()` ưu tiên SD nếu đã mount, sau đó tới LittleFS. `BruceConfig::saveFile()` ghi LittleFS rồi sao chép sang SD khi có; pin config cũng có đường đồng bộ. Vì vậy, bản cấu hình trên SD có thể ảnh hưởng hành vi khi boot.

### 12.2. Độ bền dữ liệu

Đường `saveFile()` đang ghi trực tiếp vào file đích bằng `FILE_WRITE`, không thể hiện chuỗi ghi file tạm rồi rename để commit nguyên tử. Mất nguồn giữa lúc ghi là một rủi ro cần thử nghiệm.

`begin_storage()` gọi format LittleFS nếu mount ban đầu thất bại rồi thử lại. Đây là hành vi phục hồi có thể xóa dữ liệu filesystem; cần biết khi điều tra mất cấu hình.

Mật khẩu Wi-Fi, thông tin WebUI và session token được serialize vào JSON. `BruceConfig::saveFile()` còn in JSON cấu hình ra Serial. Đây là quan sát trực tiếp trong code, không phải giả thuyết rằng chỉ có log khi bật debug. [S02][S07][S33]

### 12.3. Partition flash

| Layout | App factory | Filesystem | Phần khác |
|---|---|---|---|
| `custom_8Mb.csv` | Offset `0x10000`, size `0x4E0000` | Offset `0x4F0000`, size `0x300000` | NVS và coredump |
| `custom_16Mb.csv` | Offset `0x10000`, size `0x470000` | Offset `0x480000`, size `0xB70000` | NVS và coredump |

Partition được đặt tên/subtype `spiffs`, trong khi cấu hình build chọn LittleFS. Không nên suy ra filesystem đang sử dụng chỉ từ tên partition.

Hai layout này dùng một app factory; không phải sơ đồ OTA hai slot A/B. Các cách cài qua launcher hoặc updater cần xét profile riêng. Bản 16 MB cũng không có app partition lớn hơn bản 8 MB; phần flash tăng chủ yếu dành cho dữ liệu. [S34][S41]

## 13. Cách tổ chức và thiết kế code

### 13.1. Các mẫu thiết kế hiện diện

- **Adapter:** display HAL và `M5SysWireAdapter`.
- **Interface/đa hình:** `MenuItemInterface`, `RFIDInterface`, `SerialDevice`.
- **Callback/command:** `Option`, lambda menu, handler CLI.
- **Table-driven:** registry protocol và preset RF.
- **Session/lifecycle:** `RfRxSession::begin/poll/end`.
- **Weak hook:** board ghi đè hành vi mặc định.
- **Conditional compilation:** chọn tính năng, board và backend.
- **Producer/consumer:** queue RF ISR và queue lệnh.
- **State machine:** decoder, trạng thái interpreter và các vòng UI.

Các mẫu này được áp dụng không đồng đều. Có class và interface ở một số vùng; vùng khác vẫn dùng hàm tự do, global và `#if` trực tiếp.

### 13.2. Coupling cần chú ý

`globals.h` và singleton/global trong `main.cpp` giúp gọi dịch vụ thuận tiện, nhưng khiến một module kéo theo UI, cấu hình và driver.

Ví dụ `RfCodes` nằm trong `structs.h`, file này include display và RMT. Vì vậy, ngay cả model dữ liệu RF cũng không hoàn toàn độc lập với nền tảng nhúng.

Hệ quả khi sửa code:

- Sửa pin/config phải kiểm tra caller menu, CLI, boot và lưu file.
- Sửa protocol phải kiểm tra receive, encode, loader/saver và alias.
- Sửa display phải kiểm tra backend màn hình thật và headless.
- Sửa driver phải kiểm tra bus đang chia sẻ với TFT/SD.
- Sửa binding JavaScript phải kiểm tra generator và header được sinh.

### 13.3. Quy ước và độ nhất quán

`.clang-format` dùng LLVM, thụt bốn dấu cách và giới hạn cột 110. Repo có quy ước format, nhưng tên file/kiểu đặt tên vẫn pha trộn như `LoRaRF`, `NRF24`, `rf_scan`.

Các file `.bak`, comment lịch sử và tài liệu roadmap có thể không phản ánh implementation hiện tại. Không nên xem checklist README là source of truth khi code đã đổi.

Thư mục protocol RF là ví dụ tái cấu trúc tốt: tập trung timing/preset và ghi rõ hợp đồng bên ngoài cần ổn định. Tuy nhiên, README ở đó tham chiếu `.claude/rf_contract.md`; file này không có trong danh sách tracked của checkout khảo sát. [S19][S28]

## 14. Build, đóng gói và CI

### 14.1. Pipeline

```mermaid
flowchart LR
    Env["Environment + board JSON"] --> Deps["Resolve lib_deps"]
    Deps --> Hooks["Pre-build scripts"]
    Hooks --> Gen["Web gzip / JS headers / patches"]
    Gen --> Compile["Compile + LTO + link"]
    Compile --> Bin["firmware.bin"]
    Bin --> Merge["build.py ghép bootloader + partition + app"]
    Merge --> Artifact["Bruce-environment.bin"]
    Artifact --> CI["CI artifact / release"]
```

Các hook đáng chú ý:

| Script | Trách nhiệm |
|---|---|
| `patch.py` | Vá một phần framework và nhúng tài nguyên WebUI |
| `pre_build_current_year.py` | Sinh thông tin năm |
| `gen_mqjs_headers.py` | Sinh header cho interpreter |
| `patch_library_conflicts.py` | Vá dependency theo pattern |
| `flto_prep.py` | Chuẩn bị cho build LTO |
| `build.py` | Ghép binary và kiểm tra kích thước trong các nhánh được triển khai |

`build.py` chọn offset bootloader theo MCU: ESP32 `0x1000`, ESP32-S3 `0x0000`, ESP32-C5 `0x2000`; trường hợp khác dùng fallback. Vì CI cũng có C6, cần kiểm tra artifact/offset thực tế nếu thay đổi quy trình đóng gói, không tự xem fallback là đúng cho mọi MCU. [S25][S26][S39][S45][S46]

### 14.2. Build theo repo

Ví dụ dùng các environment đã có:

```sh
platformio run -e esp32-s3-devkitc-1
platformio run -e esp32-s3-devkitc-1-psram
platformio run -e reaper
```

Đây là lệnh build tham khảo, chưa được thực thi trong lượt phân tích này. Arduino CLI dùng cho sketch độc lập không thay thế trực tiếp pipeline PlatformIO có script hook của Bruce.

### 14.3. Kiểm thử hiện có

- `PR_check.yml` build một matrix đại diện gồm nhiều họ MCU và một profile launcher.
- `buil_parallel.yml` build nhiều environment, cache dependency và tạo artifact.
- `PR_All_envs.yml` cho phép build nhiều environment theo PR được chỉ định.
- RF có các hàm self-test trong source; README mô tả golden timing và loopback OTA.
- Không thấy thư mục test suite được tracked như cây minh họa trong `LAYOUT.md`.

CI build cho biết code có thể biên dịch trong môi trường tương ứng. Nó không chứng minh dây đúng, bus không tranh chấp, protocol tương thích ngoài thực tế hay firmware không mất dữ liệu khi mất nguồn.

Chưa chạy lại CI, self-test hoặc loopback được README tuyên bố. [S19][S25]

### 14.4. Khả năng tái lập

Các commit cố định cho ST25R3916/RFAL giúp patch ổn định. Tuy nhiên, các Git URL không khóa revision và version range khác có thể thay đổi giữa hai lần build cùng commit Bruce.

Patch bằng chuỗi/pattern cũng phụ thuộc nội dung dependency. Báo cáo xem đây là rủi ro bảo trì có bằng chứng từ cấu hình, không khẳng định build hiện tại đang hỏng.

Dockerfile có `build-essential`; workflow CI cài thêm `gcc-multilib` và `libc6-dev-i386`. Sự khác nhau này đáng kiểm tra khi generator mquickjs cần toolchain host 32-bit. [S01][S26][S35]

## 15. Thiết kế bảo mật và ranh giới tin cậy

Đây là phân tích cơ chế bảo vệ chính firmware và dữ liệu của nó.

### 15.1. WebUI

- HTTP server mặc định dùng cổng 80.
- Đăng nhập so sánh username/password với cấu hình.
- Session nằm trong cookie `BRUCESESSION`; cookie login có `HttpOnly`.
- Các handler được khảo sát dùng `checkUserWebAuth()`.
- Không thấy TLS trong đường WebUI này.
- Cookie login được khảo sát không đặt `Secure` hoặc `SameSite`.
- Cấu hình mặc định chứa credential WebUI và mật khẩu AP cố định.

Do đó, có xác thực session nhưng không thể xem kết nối mặc định là kênh quản trị được mã hóa. Chưa kiểm thử CSRF, session expiry, toàn bộ route hoặc fuzz upload; không gán kết luận khai thác được khi chưa kiểm chứng. [S16][S33][S42]

### 15.2. Lưu trữ và log

JSON chứa credential và session. Việc in JSON ra Serial mở rộng nơi dữ liệu nhạy cảm xuất hiện. Có chức năng mã hóa tệp riêng không đồng nghĩa toàn bộ cấu hình đã được mã hóa at-rest.

### 15.3. Script và kết nối gần

Script có quyền gọi binding thiết bị. ESP-NOW trong `EspConnection::addPeer` đặt `encrypt=false`. Cả hai đều cần được hiểu là ranh giới tin cậy của thiết kế hiện tại, không phải chỉ là chi tiết UI. [S14][S29]

## 16. Phát hiện, mức chắc chắn và tác động

### 16.1. Lỗi logic được xác định từ source

| Phát hiện | Bằng chứng | Tác động và giới hạn kết luận |
|---|---|---|
| Validation pin nhận bản sao | `validateSpiPins(SPIPins value)`; I2C/UART cũng tương tự | Thay đổi chuẩn hóa không quay lại dữ liệu gốc |
| Gán nhầm trong setter W5500 | `setW5500Pins()` gán `LoRa_bus = value` | Nếu gọi hàm này sẽ sửa nhầm bus; chưa thấy caller đang hoạt động ngoài khai báo/định nghĩa |
| Vòng scan CLI không bảo đảm thoát | `while (max_loops || !check(EscPress))` và giảm counter | Counter âm vẫn true; phím thoát cũng bị short-circuit khi counter khác 0 |
| Scan CLI khởi đầu sai dải | `float freq = 0` | `setMHZ()` thay tần số ngoài miền bằng 433.92, nhưng biến vòng lặp vẫn bắt đầu 0 |
| Alias SCK/MISO bị đảo ở T-Embed | `SCK = SPI_MISO_PIN`, `MISO = SPI_SCK_PIN` | Consumer dùng alias chuẩn nhận chân sai; macro `CC1101_*` lại dùng trực tiếp SPI macro, nên không kết luận toàn bộ CC1101 hỏng |

Nguồn: [configPins.cpp][S07], [rf_scan.cpp][S20], [RF CLI][S36], [T-Embed pin header][S10].

Ở lỗi scan, code không đơn thuần “yêu cầu chip chạy 0 MHz”: wrapper đã có fallback. Vấn đề là tần số áp dụng và biến tracking không còn đồng bộ, đồng thời thời gian đi tới dải yêu cầu bị sai.

Cũng không kết luận `setSpiPins()` làm mọi thay đổi GUI mất hiệu lực. Caller trong `settings.cpp` gán `value = points` trước khi gọi setter; lỗi chắc chắn nằm ở validation nhận bản sao. [S37]

### 16.2. Rủi ro thiết kế cần kiểm thử thêm

| Rủi ro | Bằng chứng | Kiểm tra phù hợp |
|---|---|---|
| Chọn nhầm bus SPI | Nhận diện TFT/SD theo MOSI | Cấu hình cùng MOSI nhưng khác SCK/MISO |
| Mất config khi mất nguồn | Ghi trực tiếp file đích | Cắt nguồn có kiểm soát trong lúc save |
| Mất dữ liệu khi mount lỗi | Boot tự format LittleFS | Thử ảnh filesystem hỏng trên môi trường thử |
| Đường phản hồi CLI không gắn ID | Queue bool, timeout 20 ms | Lệnh lâu, nhiều caller và phản hồi cũ |
| Thiếu tài nguyên RMT gây abort | Một số chỗ dùng `ESP_ERROR_CHECK` | Cạn kênh hoặc cấu hình ngoại vi không hợp lệ |
| Tranh chấp trạng thái | Global input/menu, nhiều task | UI và CLI/WebUI đồng thời |
| Kết quả build thay đổi | Dependency không khóa toàn bộ | Build sạch lặp lại với dependency snapshot |
| Lộ cấu hình trong log | Serialize toàn bộ config ra Serial | Kiểm tra log sau thay đổi setting |

Các hàng này không phải tất cả đều là lỗi đã tái hiện. Báo cáo đề xuất kiểm tra đúng chỗ có bằng chứng, không suy rộng thành kết luận toàn bộ firmware mất ổn định.

### 16.3. Những kết luận không được source bảo đảm

- Mọi board trong README đều hỗ trợ mọi chức năng đồng thời.
- Mọi preset RF đều có decoder hoàn chỉnh.
- RAW là IQ hoặc bản ghi RF không mất thông tin.
- Build pass có nghĩa schematic và firmware khớp tuyệt đối.
- Có PSRAM thì mọi vấn đề thiếu DMA memory được giải quyết.
- Có session cookie thì WebUI có TLS.
- Có file license chung thì mọi tài sản bên thứ ba đều cùng license.
- Tuyên bố test trong README là kết quả của lượt kiểm tra này.

## 17. Hướng đọc code và mở rộng đúng cấu trúc

### 17.1. Đọc kiến trúc theo thứ tự

1. `platformio.ini` và profile board để biết binary sẽ chứa gì.
2. Board JSON, pin header, `interface.cpp` để hiểu phần cứng.
3. `src/main.cpp` để hiểu boot và task.
4. `globals.h`, config và bus HAL để hiểu trạng thái dùng chung.
5. `main_menu.cpp` và menu của module.
6. Module nghiệp vụ, driver và model dữ liệu.
7. CLI, binding JavaScript và filesystem để kiểm tra các đường gọi khác.
8. Workflow CI và script build để hiểu artifact cuối.

### 17.2. Thêm một bo mới

Phạm vi thường gồm board JSON, INI, pin header, board interface, backend display và partition. Sau đó xác nhận boot, input, bus, storage và nguồn. Thêm vào matrix CI nếu dự án muốn duy trì hỗ trợ.

Không chỉ sao chép số GPIO. Cần xác nhận USB mode, flash/PSRAM, nguồn radio, controller SPI/I2C và pin bị chia sẻ.

### 17.3. Thêm một chức năng

Đặt chức năng vào nhóm module phù hợp. Dùng menu/CLI hiện có làm entry point. Tách logic có thể dùng chung khỏi render khi thực tế có nhiều caller. Không tạo thêm framework plugin C++ nếu nhu cầu chỉ là một module tĩnh.

Với RF, giữ timing và preset trong `protocols/`. Với RFID, giữ hợp đồng `RFIDInterface` và trả trạng thái không hỗ trợ rõ ràng. Với script, cập nhật binding cùng generator/registration.

### 17.4. Thứ tự cải thiện đề xuất

1. Sửa validation pin và lỗi vòng scan có bằng chứng rõ.
2. Kiểm tra setter sai và alias board sai trước khi mở rộng phần cứng.
3. Cải thiện bảo toàn config và tránh in credential ra log.
4. Làm rõ giao thức queue CLI khi có nhiều caller.
5. Khóa các dependency Git quan trọng và thống nhất Docker/CI.
6. Bổ sung test nhỏ cho parser, protocol timing, validation và giới hạn vòng lặp.
7. Chỉ sau đó cân nhắc tái cấu trúc global hoặc ownership tài nguyên lớn.

Đây là đề xuất trong phạm vi repo; không có sửa code firmware nào được thực hiện trong lượt báo cáo.

## 18. Giấy phép và tài sản bên thứ ba

Repo công bố AGPL-3.0-or-later. `THIRD_PARTY.md` ghi nhận nguồn gốc các phần RF/NFC từ hệ Flipper/Momentum và các thư viện khác.

Phải phân biệt:

- Code Bruce.
- Code phái sinh đã chỉnh sửa.
- Thư viện vendored.
- Dependency tải khi build.
- Tài nguyên và dữ liệu giao thức.

Không suy ra license của driver CC1101 cũng là license của toàn bộ RF module. Không xem việc tách một file khỏi repo là tự động loại bỏ attribution hoặc nghĩa vụ license của file đó.

Báo cáo chỉ ghi nhận nội dung license trong repo; không thay thế thẩm định pháp lý hay rà soát từng dependency bên ngoài. [S27]

## 19. Giới hạn xác minh của báo cáo

Đã thực hiện:

- Đối chiếu HEAD remote với checkout.
- Thống kê file và environment từ Git/config.
- Đọc build pipeline, boot, HAL, menu, cấu hình, WebUI, CLI và interpreter.
- Đọc pipeline RF, registry/preset, model và các đường scan.
- Kiểm tra interface và đường tích hợp đại diện cho các subsystem còn lại.
- Đọc text và xem bản render toàn trang của hai schematic PDF.
- Kiểm tra caller liên quan trước khi kết luận về setter và scan.
- Gắn nguồn cố định theo commit cho các phần chính.

Chưa thực hiện:

- Build/nạp toàn bộ Bruce hoặc chạy chức năng trên thiết bị trong lượt này.
- Chạy test OTA, benchmark, đo RAM dưới tải hoặc stress bus.
- Kiểm toán từng dòng của 784 file C/C++.
- Kiểm tra từng BOM, Gerber, netlist và tính khả thi sản xuất.
- Tải và kiểm toán source của tất cả dependency ngoài repo.
- Kiểm thử bảo mật động hoặc phát RF.

Vì vậy, báo cáo đủ làm bản đồ kiến trúc và cơ sở lập kế hoạch phát triển. Nó không phải chứng nhận chất lượng sản xuất, tương thích RF hoặc an toàn hệ thống.

## 20. Chỉ mục nguồn cố định theo commit

Các mã nguồn dưới đây là điểm truy vết cho báo cáo. Một nguồn là thư mục khi nội dung được phân bố trên nhiều file; các phát hiện cụ thể liên kết trực tiếp tới file hoặc dòng.

- [S01 — Cấu hình build và dependency][S01]
- [S02 — Khởi động và task hệ thống][S02]
- [S03 — Menu chính][S03]
- [S04 — Hợp đồng board interface][S04]
- [S05 — SPI/I2C HAL][S05]
- [S06 — Model pin và bus][S06]
- [S07 — Lưu cấu hình và validation pin][S07]
- [S08 — ESP-General: profile, pin và interface][S08]
- [S09 — RF Reaper: pin map][S09]
- [S10 — T-Embed: pin map hai biến thể][S10]
- [S11 — MenuItemInterface][S11]
- [S12 — Queue và task Serial][S12]
- [S13 — Kiểm tra bộ nhớ DMA cho radio][S13]
- [S14 — JavaScript interpreter và bindings][S14]
- [S15 — Display HAL và backend][S15]
- [S16 — WebUI server][S16]
- [S17 — RF init, bus, calibration và RMT][S17]
- [S18 — RF capture và decoder][S18]
- [S19 — RF protocol registry, preset và hợp đồng][S19]
- [S20 — RF scan và vòng scan CLI][S20]
- [S21 — RF RSSI spectrum][S21]
- [S22 — Interface NFC/RFID][S22]
- [S23 — LoRa SX1276/SX1262][S23]
- [S24 — nRF24 RPD spectrum][S24]
- [S25 — Workflow CI][S25]
- [S26 — Sinh header mquickjs][S26]
- [S27 — Giấy phép và nguồn gốc code][S27]
- [S28 — Tài liệu bố cục lịch sử][S28]
- [S29 — ESP-NOW Connect][S29]
- [S30 — Schematic Smoochie V2][S30]
- [S31 — Schematic Pirata][S31]
- [S32 — Toàn bộ module][S32]
- [S33 — Cấu hình chung và serialize][S33]
- [S34 — Partition 16 MB][S34]
- [S35 — Docker build environment][S35]
- [S36 — Handler CLI RF][S36]
- [S37 — Caller menu thay đổi pin][S37]
- [S38 — WebUI JavaScript và canvas][S38]
- [S39 — Đóng gói binary][S39]
- [S40 — Roadmap 2.0][S40]
- [S41 — Partition 8 MB][S41]
- [S42 — Giá trị cấu hình mặc định][S42]
- [S43 — Board manifest ESP-General][S43]
- [S44 — Reaper build profile][S44]
- [S45 — Vá framework và nhúng WebUI][S45]
- [S46 — Vá dependency][S46]

[S01]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/platformio.ini
[S02]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/main.cpp
[S03]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/main_menu.cpp
[S04]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/include/interface.h
[S05]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/bus_HAL.cpp
[S06]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/configPins.h
[S07]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/configPins.cpp#L352
[S08]: https://github.com/BruceDevices/firmware/tree/a59213f3ec6cd302fa32c2042b2700c9c24d991a/boards/ESP-General
[S09]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/boards/reaper/pins_arduino.h
[S10]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/boards/lilygo-t-embed-cc1101/pins_arduino.h
[S11]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/include/MenuItemInterface.h
[S12]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/serialcmds.cpp
[S13]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/radio_mem.h
[S14]: https://github.com/BruceDevices/firmware/tree/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/modules/bjs_interpreter
[S15]: https://github.com/BruceDevices/firmware/tree/a59213f3ec6cd302fa32c2042b2700c9c24d991a/lib/HAL/display
[S16]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/wifi/webInterface.cpp
[S17]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/modules/rf/rf_utils.cpp
[S18]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/modules/rf/protocols/rf_decoder.cpp
[S19]: https://github.com/BruceDevices/firmware/tree/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/modules/rf/protocols
[S20]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/modules/rf/rf_scan.cpp#L745
[S21]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/modules/rf/rf_spectrum.cpp
[S22]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/modules/rfid/RFIDInterface.h
[S23]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/modules/lora/LoRaRF.cpp
[S24]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/modules/NRF24/nrf_spectrum.cpp
[S25]: https://github.com/BruceDevices/firmware/tree/a59213f3ec6cd302fa32c2042b2700c9c24d991a/.github/workflows
[S26]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/gen_mqjs_headers.py
[S27]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/THIRD_PARTY.md
[S28]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/LAYOUT.md
[S29]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/connect/esp_connection.cpp
[S30]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/pcbs/Bruce_PCB_smoochie/Bruce_PCB_v2_Schematic.pdf
[S31]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/pcbs/StickCPlus_PCB_Pirata/Pirata%20Board%20Schematics.pdf
[S32]: https://github.com/BruceDevices/firmware/tree/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/modules
[S33]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/config.cpp
[S34]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/custom_16Mb.csv
[S35]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/docker/Dockerfile.ci
[S36]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/serial_commands/rf_commands.cpp#L246
[S37]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/settings.cpp#L1498
[S38]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/embedded_resources/web_interface/index.js
[S39]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/build.py
[S40]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/2.0_road_path.md
[S41]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/custom_8Mb.csv
[S42]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/src/core/config.h
[S43]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/boards/_boards_json/ESP-General.json
[S44]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/boards/reaper/reaper.ini
[S45]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/patch.py
[S46]: https://github.com/BruceDevices/firmware/blob/a59213f3ec6cd302fa32c2042b2700c9c24d991a/patch_library_conflicts.py

