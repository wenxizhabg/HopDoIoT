# ESP chính — Khối điều khiển trung tâm

Firmware ESP-IDF 6.1 cho ESP32-C3: đọc mọi đầu vào, chạy FSM, lo mạng và web, gửi trạng thái sang ESP phụ.
Tổng quan hai khối và gói UART: [README gốc](../README.md).

## 1. Chân

| Linh kiện | Chân |
|---|---|
| PN532 (I2C 100 kHz, địa chỉ 0x24) | SDA IO2, SCL IO3 |
| Rotary encoder | CLK IO10, DT IO1, SW IO0 |
| Công tắc cửa ngăn 1 / 2 / 3 | IO7 / IO6 / IO5 (kéo lên trong) |
| Phát hiện adapter | IO4: 1 = có adapter, 0 = chạy pin |
| UART sang ESP phụ | TX IO21 |

## 2. Luồng xử lý

```
 ĐẦU VÀO                                          XỬ LÝ                        ĐẦU RA
 rotary_encoder  (ngắt)     XOAY, NHAN      ──┐
 cong_tac        (task)     NGAN            ──┤
 pn532           (task)     THE             ──┤
 nguon_adapter   (task)     NGUON_ADAPTER   ──┼──> hàng đợi ──> taskFSM ──┬──> states_transfer ──> UART ──> ESP phụ
 mang            (sự kiện)  CAP_WIFI_...    ──┤    sự kiện                │
 web             (HTTP)     WEB_...         ──┘    (16 phần tử)           └──> layThongTinWeb() ──> web đọc
```

- Mọi đầu vào gửi sự kiện `SuKien` (khai báo ở `main/su_kien.h`) vào cùng một hàng đợi.
- `taskFSM` là nơi duy nhất sửa trạng thái tủ. Web chỉ đọc ảnh chụp qua `layThongTinWeb()` và gửi sự kiện.
- Mỗi vòng `taskFSM` (tối đa 100 ms): xử lý sự kiện, kiểm tra hết giờ, kiểm tra khóa sau khởi động, kiểm tra đi ngủ, gửi trạng thái sang ESP phụ.

## 3. Task

| Task | Ưu tiên | Chu kỳ | Module |
|---|---|---|---|
| taskFSM | 5 | chờ sự kiện tối đa 100 ms | fsm |
| quetThe | 4 | 500 ms (chỉ ở màn chính) | pn532 |
| taskDocCongTac | 4 | 20 ms | cong_tac |
| taskDocNguonAdapter | 4 | 20 ms | nguon_adapter |
| taskCapWifi | 3 | chờ lệnh bật / tắt BLE | mang |
| httpd | mặc định | theo request | web |
| Ngắt GPIO encoder | — | mỗi sườn CLK / DT / SW | rotary_encoder |

## 4. Module (`main/`)

| Module | Việc làm | Chi tiết |
|---|---|---|
| `fsm/` | Bảng điều hướng 16 màn / 63 dòng, thời gian chờ, khóa ngăn, ngủ, gửi trạng thái | [fsm.txt](main/fsm/fsm.txt) |
| `mang/` | Wi-Fi, SNTP, cấp Wi-Fi qua BLE, trạng thái mạng 3 mức | [mang.txt](main/mang/mang.txt) |
| `totp/` | Tạo khóa, chuỗi QR `otpauth://`, kiểm tra mã TOTP | [totp.txt](main/totp/totp.txt) |
| `pn532/` | Frame lệnh I2C, quét UID thẻ, PowerDown | [README.txt](main/pn532/README.txt) |
| `web/` | Trang `/quantri`, API, trang `/log` | [web.txt](main/web/web.txt) |
| `rotary_encoder/` | Ngắt CLK / DT: bảng chuyển trạng thái, 1 nấc gửi XOAY ±1. Ngắt SW: lọc 50 ms, gửi NHAN (0 = nhấn, 1 = thả) | — |
| `cong_tac/` | Đọc 3 công tắc mỗi 20 ms, đổi mức thì gửi NGAN. Trước khi ngủ: bỏ kéo lên, tắt đầu vào | — |
| `nguon_adapter/` | Đọc IO4 mỗi 20 ms, đổi mức thì gửi NGUON_ADAPTER | — |
| `log_web/` | `inLog()`: in ra UART và giữ 2 KB cho trang `/log` | — |
| `states_transfer` | Mã hóa COBS, gửi gói trạng thái / QR qua UART1. Trước khi ngủ: giữ TX mức cao | — |
| `main.c` | Khởi tạo theo thứ tự: công tắc + adapter (đọc ngay) → UART → FSM → mạng → web → encoder → PN532. In lý do reset. | — |

## 5. Build và nạp

```
source ~/.espressif/tools/activate_idf_v6.1.1.sh
idf.py build flash monitor
```

- `sdkconfig.defaults`: flash 4 MB, phân vùng 1 app lớn, BLE NimBLE, provisioning Security 1, 3 máy chủ NTP, không bật trở kéo khi deep sleep.
- `main/idf_component.yml`: thêm `espressif/network_provisioning`.
- Trang web `web/quantri.html` được nhúng vào firmware (`EMBED_TXTFILES`).
