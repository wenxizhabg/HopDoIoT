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
    SU_KIEN_CAP_WIFI_XONG = 7,      // Wi-Fi mới đã có IP và app đã đọc kết quả (điện thoại ngắt BLE)
    SU_KIEN_CAP_WIFI_TRANG_THAI = 8,// điện thoại kết nối / ngắt / gửi Wi-Fi / lỗi... (ở trangThaiCap)
    SU_KIEN_WEB_DANG_NHAP = 9,      // web: nhập đúng mã quản trị
    SU_KIEN_WEB_QUAY_LAI = 10,      // web: bấm Quay lại (màn WEB: đăng xuất; chờ mở cửa: hủy, khóa lại)
    SU_KIEN_WEB_MO_NGAN = 11,       // web: mở ngăn soNgan
    SU_KIEN_WEB_THU_HOI = 12,       // web: thu hồi ngăn soNgan
}   LoaiSuKien;

// Trạng thái cấp Wi-Fi ở màn WIFI QR (SU_KIEN_CAP_WIFI_TRANG_THAI, gửi nguyên sang ESP phụ)
#define CAP_CHO_DIEN_THOAI      0   // đang phát BLE, chờ quét QR
#define CAP_SAI_MAT_KHAU        1   // Wi-Fi gửi tới sai mật khẩu
#define CAP_KHONG_THAY_MANG     2   // không thấy Wi-Fi gửi tới
#define CAP_DA_KET_NOI          3   // điện thoại đã kết nối BLE
#define CAP_SAI_POP             4   // mã trong QR không khớp (quét QR cũ)
#define CAP_DANG_VAO_WIFI       5   // đã nhận tên + mật khẩu, đang thử vào Wi-Fi
#define CAP_DA_VAO_WIFI         6   // đã có IP, chờ app đọc kết quả
#define CAP_DA_NGAT             7   // điện thoại ngắt BLE giữa chừng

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
        uint8_t trangThaiCap;       // SU_KIEN_CAP_WIFI_TRANG_THAI: CAP_...
    };
    
} SuKien;
