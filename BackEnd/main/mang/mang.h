#pragma once
#include "freertos/idf_additions.h"
#include <stdbool.h>

// Mạng = Wi-Fi station + đồng bộ giờ SNTP + cấp Wi-Fi qua BLE (app "ESP BLE Provisioning").
//
// FSM dùng:
//   khoiTaoMang()          lúc khởi động / thức dậy: có Wi-Fi trong RTC RAM thì tự kết nối
//   layTrangThaiMang()     mỗi vòng: MẤT / CHƯA CÓ GIỜ / ĐỦ (icon wifi, nút Quản trị đi đâu)
//   batDauCapWifi()        vào màn WIFI QR: sinh mã pop + chuỗi QR, bật BLE
//   layChuoiQR()           chuỗi JSON để ESP phụ vẽ QR
//   dungCapWifi()          rời màn WIFI QR (Quay lại / hết giờ)
// Kết quả báo về FSM qua hàng đợi: SU_KIEN_CAP_WIFI_XONG, SU_KIEN_CAP_WIFI_LOI, SU_KIEN_CO_GIO.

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
