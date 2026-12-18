#ifndef STATES_TRANSFER_H
#define STATES_TRANSFER_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Byte đầu tiên của mỗi gói cho biết loại gói (PHẢI khớp BackEnd/main/states_transfer.h)
#define LOAI_GOI_TRANG_THAI 0x01    // [0x01] [struct TrangThaiHeThong]
#define LOAI_GOI_QR         0x02    // [0x02] [chuỗi JSON QR cấp Wi-Fi, không có '\0']

#define SO_O_MA         6       // mã quản trị 6 số
#define O_CHUA_NHAP     0xFF    // maDangNhap[i]: ô chưa nhập số nào

// Chép nguyên từ BackEnd/main/states_transfer.h: hai bên PHẢI giống hệt từng trường
// (gửi nguyên struct qua UART, hai đầu cùng là ESP32-C3 nên bố cục byte giống nhau).
typedef struct {
    uint8_t manHinh;                // ManHinh 0..15 (theo luong_giao_dien.txt)
    uint8_t thongBao;               // trường hợp của màn 05 THÔNG BÁO
    uint8_t nganDangThaoTac;        // k: 0..2
    uint8_t nutDangChon;            // vị trí con trỏ trên màn
    uint8_t soGiayConLai;           // N giây đếm ngược; 0 = màn không đếm
    bool    nganDaLienKet[3];       // ngăn i đã liên kết với một thẻ
    bool    nganDangMo[3];          // ĐẦU VÀO: cửa ngăn i Open (true) / Close
    bool    nganDangKhoa[3];        // ĐẦU RA: servo ngăn i Lock (true) / Unlock
    bool    coNguonAdapter;         // true = có adapter, false = chạy pin
    uint8_t maDangNhap[SO_O_MA];    // màn 07: 0..9 hoặc O_CHUA_NHAP
    bool    dangSuaO;               // màn 07: true = ô ở con trỏ đang sửa (hiện số thật)
    uint8_t trangThaiMang;          // 0 = mất Wi-Fi, 1 = có Wi-Fi chưa có giờ, 2 = đủ (Wi-Fi + giờ)
    uint8_t gio, phut;              // giờ hiện tại (UTC+7); gio = 0xFF: chưa từng có giờ
    uint8_t ngay, thang, nam;       // ngày hiện tại, nam = năm - 2000 (chỉ đúng khi gio != 0xFF)
    uint8_t trangThaiCap;           // màn WIFI QR: CAP_... trong BackEnd/main/su_kien.h (0 = chờ điện thoại)
    uint8_t ip[4];                  // IP của tủ a.b.c.d (màn Quản trị hiện địa chỉ web), toàn 0 = chưa có
} TrangThaiHeThong;

size_t cobsGiaiMa(const uint8_t *dauVao, size_t doDai, uint8_t *dauRa);

#ifdef __cplusplus
}
#endif

#endif // STATES_TRANSFER_H
