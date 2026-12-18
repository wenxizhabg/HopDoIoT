#pragma once
#include "freertos/idf_additions.h"
#include <stdbool.h>
#include <stdint.h>

// Mạng = Wi-Fi station + đồng bộ giờ SNTP + cấp Wi-Fi qua BLE (app "ESP BLE Provisioning").
//
// FSM dùng:
//   khoiTaoMang()          lúc khởi động / thức dậy: có Wi-Fi trong RTC RAM thì tự kết nối
//   layTrangThaiMang()     mỗi vòng: MẤT / CHƯA CÓ GIỜ / ĐỦ (icon wifi, nút Quản trị đi đâu)
//   batDauCapWifi()        vào màn WIFI QR: sinh mã pop + chuỗi QR, bật BLE
//   layChuoiQR()           chuỗi JSON để ESP phụ vẽ QR
//   dungCapWifi()          rời màn WIFI QR (Quay lại / hết giờ)
//   layIP()                hiện địa chỉ trang web ở màn Quản trị
// Báo về FSM qua hàng đợi: SU_KIEN_CAP_WIFI_TRANG_THAI (điện thoại nối / ngắt / lỗi...), SU_KIEN_CAP_WIFI_XONG.

typedef enum {
    MANG_MAT,           // chưa có IP                                   -> icon wifi_off
    MANG_CHUA_GIO,      // có IP nhưng SNTP chưa thành công gần đây     -> icon wifi + dấu hỏi
    MANG_DU,            // có IP và SNTP thành công trong 3 phút qua    -> icon wifi
} TrangThaiMang;

void khoiTaoMang (QueueHandle_t hangDoi);
TrangThaiMang layTrangThaiMang ();
void batDauCapWifi ();
void dungCapWifi ();
const char* layChuoiQR ();
uint32_t layIP ();             // IP của tủ (4 byte theo thứ tự a.b.c.d trong bộ nhớ), 0 = chưa có
