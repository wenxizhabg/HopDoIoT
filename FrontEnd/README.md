# ESP phụ — Khối giao diện và chấp hành

Firmware PlatformIO + Arduino (espressif32 9.0.0) cho ESP32-C3: nhận gói từ ESP chính, vẽ giao diện LVGL lên ST7789, điều khiển 3 servo.
Tổng quan hai khối và gói UART: [README gốc](../README.md). Nội dung từng màn: [luong_giao_dien.txt](../luong_giao_dien.txt).

## 1. Chân

| Linh kiện | Chân |
|---|---|
| ST7789 320x240, SPI2 40 MHz (LovyanGFX) | SCK IO7, MOSI IO6, CS IO4, DC IO5, RST không dùng (-1) |
| Đèn nền: LEDC kênh 4, 5 kHz, 8 bit | IO3 |
| Servo ngăn 1 / 2 / 3: LEDC kênh 0 / 1 / 2, 50 Hz, 14 bit | IO10 / IO0 / IO1 |
| UART1 nhận từ ESP chính, 115200 baud | RX IO2 |

## 2. Vòng lặp (`src/main.cpp`)

`setup()`: bỏ giữ chân đèn nền → Serial USB → `servoBatDau()` (cả 3 servo nhả) → khởi tạo màn, LVGL, giao diện EEZ, hiện "Đang khởi động" → UART1.

`loop()` mỗi 5 ms:

| Bước | Hàm | Việc làm |
|---|---|---|
| 1 | `nhanTrangThai()` | Đọc tới byte `0x00`, giải COBS. Gói `0x02` → `uiApDungQR()`. Gói `0x01` đúng kích thước → chép vào `trangThaiNhan`. |
| 2 | khi có gói trạng thái | In log, `servoDatTrangThai()`, `uiApDungTrangThai()`, lưu mốc nhận gói |
| 3 | khi không có gói | Quá `NGU_SAU_MS` = 750 ms → `diNgu()` |
| 4 | `servoXuLy()` | Áp lệnh servo, mỗi lượt một servo, cách nhau 250 ms |
| 5 | `datDoSang()` | 50% (`SANG_BINH_THUONG`); 60 s không có thao tác → 20% (`SANG_CHO`) |
| 6 | `ui_tick()`, `lv_timer_handler()` | EEZ và LVGL cập nhật, vẽ lại vùng đổi |

- "Có thao tác" = gói mới khác gói cũ, không tính các trường tự đổi: đếm ngược, giờ, ngày, trạng thái mạng, IP (`coThaoTac()`).
- `diNgu()`: nhả 3 servo, tắt đèn nền, `manHinh.sleep()`, giữ chân đèn nền mức thấp, đặt đánh thức khi RX đổi mức so với lúc ngủ, deep sleep.

## 3. Giao diện (`src/app_ui.cpp`)

- Giao diện thiết kế bằng EEZ Studio (`ui_tu_khoa/ui_tu_khoa.eez-project`), code sinh ra ở `src/ui/`. Màu, font, kích thước nằm trong EEZ theo state:

| State | Dùng cho |
|---|---|
| FOCUSED | Phần tử đang chọn |
| DISABLED | Nút bị tắt (chạy pin) |
| USER_2 | Nút không dùng ở màn này (trong suốt, giữ chỗ) |
| CHECKED | Ô ngăn k |
| USER_1 | Ô ngăn có chủ |
| EDITED | Ô mã đang sửa |

- Bảng `MAN[16]`: mỗi màn một dòng gồm 3 nút (trái / giữa / phải), thứ tự con trỏ, có tô ngăn k hay không.
- `uiApDungTrangThai()` vẽ theo thứ tự: hàng nút → vùng chữ (tiêu đề, mô tả, 6 ô mã, dòng gợi ý) → cột 3 ô ngăn → thanh trạng thái → tiêu điểm. Mọi hàm `dat...` so với giá trị cũ trước khi gán.
- Chuyển màu nút, ô mã, ô ngăn: transition 60 ms.
- QR: `lv_qrcode` 148 px, chỉ cập nhật khi chuỗi đổi.
- LVGL vẽ theo dải 24 dòng (bộ đệm 320 x 24 x 2 byte), `pushImage` ra màn.

Font và hình (`src/ui/`):

| File | Nội dung |
|---|---|
| `ui_font_vn_18.c`, `ui_font_vn_24.c` | Montserrat Medium, ASCII + chữ Việt + `·…›` |
| `ui_font_icon_32.c` | Material Symbols Rounded, chỉ các ký tự trong `ui_tu_khoa/fonts/icon_map.txt` |
| `ui_image_sb_*` | Thanh trạng thái: pin / adapter, Wi-Fi đủ / dấu hỏi / mất |
| `ui_image_slot_*` | Ô ngăn: cửa đóng / mở, khóa / mở khóa |

## 4. Servo (`src/servo_ctl.cpp`)

| Lệnh | Xung |
|---|---|
| `SERVO_KHOA` | 2000 µs |
| `SERVO_MO_KHOA` | 1000 µs |
| `SERVO_NHA` | duty 0 (không xung): lúc khởi động và khi ngủ |

- `servoDatTrangThai()` chỉ ghi mục tiêu theo `nganDangKhoa[3]`; `servoXuLy()` đổi tối đa một servo mỗi 250 ms.

## 5. Build và nạp

```
~/.platformio/penv/bin/pio run -t upload
```

- `include/lv_conf.h`: cấu hình LVGL 9.5. `include/lgfx_config.hpp`: cấu hình LovyanGFX.
- `scripts/skip_lvgl_asm.py`: bỏ các file `.S` ARM của LVGL khi build cho RISC-V.
- Log qua USB-Serial-JTAG (`ARDUINO_USB_CDC_ON_BOOT=1`), 115200.
