#pragma once 
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    SU_KIEN_XOAY = 1,
    SU_KIEN_NHAN = 2,
    SU_KIEN_THE = 3,
    SU_KIEN_NGAN = 4,
    SU_KIEN_HET_GIO = 5,
    SU_KIEN_NGUON_ADAPTER = 6,
    SU_KIEN_CAP_WIFI_XONG = 7,      // điện thoại cấp Wi-Fi, Wi-Fi mới đã có IP
    SU_KIEN_CAP_WIFI_LOI = 8,       // Wi-Fi điện thoại gửi không kết nối được (lý do ở loiCapWifi)
    SU_KIEN_WEB_DANG_NHAP = 9,      // web: nhập đúng mã quản trị
    SU_KIEN_WEB_QUAY_LAI = 10,      // web: bấm Quay lại (màn WEB: đăng xuất; chờ mở cửa: hủy, khóa lại)
    SU_KIEN_WEB_MO_NGAN = 11,       // web: mở ngăn soNgan
    SU_KIEN_WEB_THU_HOI = 12,       // web: thu hồi ngăn soNgan
}   LoaiSuKien;

// Lý do cấp Wi-Fi lỗi (SU_KIEN_CAP_WIFI_LOI, gửi nguyên sang ESP phụ)
#define LOI_WIFI_KHONG              0
#define LOI_WIFI_SAI_MAT_KHAU       1
#define LOI_WIFI_KHONG_THAY_MANG    2

#define DO_DAI_UID 4
typedef struct {
    LoaiSuKien loaiSuKien;
    union {
        int8_t giaTriXoay;
        int8_t giaTriNhan;
        uint8_t giaTriTheUID [DO_DAI_UID];
        struct {                    // SU_KIEN_NGAN, SU_KIEN_WEB_MO_NGAN, SU_KIEN_WEB_THU_HOI
            uint8_t soNgan;         // ngăn 1..3
            bool giaTriDongMo;   // mức công tắc đọc được (0/1)
        };
        bool coNguonAdapter;        // SU_KIEN_NGUON_ADAPTER: 1 = có nguồn adapter, 0 = đang chạy pin
        uint8_t loiCapWifi;         // SU_KIEN_CAP_WIFI_LOI: LOI_WIFI_...
    };
    
} SuKien;
