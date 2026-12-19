# Tủ đồ thông minh 3 ngăn — IoT

Tủ giữ đồ 3 ngăn: chạm thẻ RFID/NFC để nhận ngăn, chạm lại để lấy đồ. Quản trị trên tủ bằng núm xoay hoặc từ xa qua trình duyệt, đăng nhập bằng mã TOTP.

Tài liệu khác ở tầng này:

| File | Nội dung |
|---|---|
| [tinh_nang.md](tinh_nang.md) | Các tính năng nổi bật |
| [huong_dan_su_dung.md](huong_dan_su_dung.md) | Cách dùng từng bước, các mốc thời gian, xử lý tình huống |
| [luong_giao_dien.txt](luong_giao_dien.txt) | 16 màn hình: chữ hiện, nút, chuyển màn, thời gian chờ (chung cho hai khối) |
| [SCH_Schematic1_1-P1_2026-12-12.svg](SCH_Schematic1_1-P1_2026-12-12.svg) | Sơ đồ nguyên lý |

---

## 1. Hai khối

```
                 ┌──────────────────────────┐  UART 1 chiều  ┌──────────────────────────┐
 PN532 (I2C) ──> │                          │  115200 baud   │                          │ ──> Màn ST7789 320x240
 Encoder ──────> │  ESP CHÍNH  (BackEnd/)   │ ─────────────> │  ESP PHỤ  (FrontEnd/)    │ ──> Đèn nền (PWM)
 3 công tắc ───> │  ESP-IDF, FreeRTOS       │                │  Arduino, LVGL           │ ──> 3 servo khóa
 Chân adapter ─> │  logic tủ, mạng, web     │                │  vẽ giao diện, giữ khóa  │
                 └──────────────────────────┘                └──────────────────────────┘
                        │ Wi-Fi / BLE
                        └──> router (SNTP, web quản trị), điện thoại (cấp Wi-Fi)
```

| Khối | Phần cứng | Việc làm | Chi tiết |
|---|---|---|---|
| ESP chính | ESP32-C3, PN532, rotary encoder, 3 công tắc hành trình, chân phát hiện adapter | Đọc mọi đầu vào, chạy máy trạng thái (FSM), Wi-Fi, SNTP, cấp Wi-Fi qua BLE, TOTP, web quản trị | [BackEnd/README.md](BackEnd/README.md) |
| ESP phụ | ESP32-C3, màn TFT ST7789 320x240, 3 servo | Nhận trạng thái, vẽ màn hình, đặt servo theo trạng thái | [FrontEnd/README.md](FrontEnd/README.md) |

ESP phụ không có logic riêng: nhận gói nào thì vẽ và đặt servo theo gói đó.

## 2. Giao tiếp giữa hai khối

- UART một chiều ESP chính → ESP phụ, 115200 baud, khung COBS, mỗi khung kết thúc bằng byte `0x00`.
- 2 loại gói:

| Byte đầu | Nội dung |
|---|---|
| `0x01` | Trạng thái `TrangThaiHeThong`: màn, thông báo, ngăn đang thao tác, con trỏ, đếm ngược, 3 ngăn (có chủ / cửa / servo), 6 ô mã, nguồn, mạng, giờ, bước cấp Wi-Fi, IP |
| `0x02` | Chuỗi QR, chỉ ở 2 màn QR, gửi trước gói trạng thái |

- Gửi ngay khi trạng thái đổi, không đổi thì gửi lại mỗi 250 ms.
- Struct `TrangThaiHeThong` khai báo giống hệt ở `BackEnd/main/states_transfer.h` và `FrontEnd/src/states_transfer.h`.

## 3. Nguồn, ngủ và dữ liệu

| Tình huống | Hệ thống làm gì |
|---|---|
| Có adapter | Nuôi cả hệ thống, kể cả servo. Không ngủ. |
| Mất adapter (chạy pin) | Các nút mở ngăn bị tắt; vẫn nhận thẻ và vào quản trị. |
| Chạy pin, ở màn chính, 30 s không thao tác | ESP chính cho PN532 ngủ, giữ mức các chân, deep sleep. ESP phụ mất 3 gói liền (750 ms) thì nhả servo, tắt màn, deep sleep. |
| Thức dậy | ESP chính: nhấn / xoay núm hoặc có adapter lại. ESP phụ: chân RX đổi mức khi ESP chính gửi gói. |

- Chủ các ngăn, giờ nhận ngăn, khóa TOTP và Wi-Fi nằm trong RTC RAM (`RTC_DATA_ATTR`): giữ qua deep sleep, mất khi cắt hẳn nguồn. Không ghi flash.

## 4. Thư mục

```
HopDoIoT/
├── README.md, tinh_nang.md, huong_dan_su_dung.md, luong_giao_dien.txt, SCH_*.svg
├── BackEnd/      ESP chính (ESP-IDF 6.1)          -> BackEnd/README.md
└── FrontEnd/     ESP phụ (PlatformIO + Arduino)   -> FrontEnd/README.md
```
