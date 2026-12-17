#pragma once
#include "freertos/idf_additions.h"
#include "su_kien.h"
#include <stdbool.h>
#include <time.h>

// mucCongTacBanDau: trạng thái đóng mở 3 ngăn lúc khởi động; coNguonAdapterBanDau: có adapter hay không
void khoiTaoFSM (QueueHandle_t hangDoi, const bool mucCongTacBanDau[3], bool coNguonAdapterBanDau);

// Ảnh chụp dữ liệu FSM cho web đọc (web chỉ đọc, muốn đổi gì thì gửi sự kiện SU_KIEN_WEB_...)
typedef struct {
    bool    dangRanh;                   // đang ở màn chính: web đăng nhập được
    bool    dangQuanTriWeb;             // web đang giữ quyền quản trị (đăng nhập -> đăng xuất / hết giờ)
    uint8_t manHinh;                    // màn tủ đang hiện (số như enum ManHinh: 3 chờ mở cửa, 4 cửa đang mở, 5 thông báo, 14 web)
    uint8_t nganDangThaoTac;            // 0..2
    uint8_t soGiayConLai;               // còn bao giây thì màn hiện tại hết giờ
    bool    coNguonAdapter;
    uint8_t UID[3][DO_DAI_UID];         // toàn 0 = ngăn trống
    time_t  thoiDiemLienKet[3];         // lúc thẻ nhận ngăn
    bool    nganDangMo[3];              // cửa mở
    bool    nganDangKhoa[3];            // servo khóa
} ThongTinWeb;

void layThongTinWeb (ThongTinWeb* thongTin);
bool kiemTraMaQuanTri (const uint8_t ma[6]);   // TOTP; chưa tạo mã thì là 000000
