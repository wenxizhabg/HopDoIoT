/*
 * app_ui.cpp - Biến TrangThaiHeThong thành hình trên màn ST7789
 *
 * Thứ tự xử lý trong uiApDungTrangThai():
 *   (1) tra bảng MAN[] để biết màn này có những nút gì, con trỏ đi qua đâu
 *   (2) vẽ hàng nút          -> veHangNut()
 *   (3) vẽ vùng chữ          -> veVungChu()   (tiêu đề, mô tả, 6 ô mã, dòng gợi ý)
 *   (4) vẽ cột 3 ô ngăn      -> veCotNgan()
 *   (5) vẽ thanh trạng thái  -> veThanhTrangThai()
 *   (6) đặt tiêu điểm (phần tử đang chọn) -> datTieuDiem()
 *
 * Nguyên tắc: mọi hàm "dat..." đều so với giá trị đang có trước khi gán.
 * LVGL chỉ vẽ lại vùng bị đổi, nên gói lặp lại 250 ms/lần không tốn công vẽ.
 *
 * Màu sắc, font, kích thước nằm hết trong EEZ (style theo state):
 *   FOCUSED  : phần tử đang được chọn
 *   DISABLED : nút bị vô hiệu
 *   USER_2   : nút không dùng ở màn này (trong suốt, vẫn giữ chỗ để bố cục không nhảy)
 *   CHECKED  : ô ngăn đang được nói tới (ngăn k)
 *   USER_1   : ô ngăn đã liên kết với một thẻ
 *   EDITED   : ô mã đang sửa
 * -> Đổi theme chỉ cần sửa trong EEZ rồi Build, không đụng file này.
 */
#include <lvgl.h>
#include <stdio.h>
#include <string.h>
#include "app_ui.h"

extern "C" {
#include "ui/screens.h"
#include "ui/images.h"
}

// ===========================================================================
// A. Các nút chức năng: icon (ký tự trong font ICON_32) + tên hiện ở dòng gợi ý
//    Icon là Material Symbols Rounded; chỉ dùng được icon có trong
//    ui_tu_khoa/fonts/icon_map.txt (font chỉ chứa các ký tự đó).
// ===========================================================================
enum NutId : uint8_t {
    N_KHONG = 0,        // vị trí này không có nút
    N_QUAY_LAI, N_XAC_NHAN, N_QUAN_TRI,
    N_NHAN_NGAN, N_MO_TAM, N_TRA_NGAN,
    N_QUAN_LY_NGAN, N_MA_MOI, N_MO_NGAN, N_THU_HOI, N_TIEP_TUC,
    N_CAU_HINH, N_WIFI_MOI
};

struct NutChucNang {
    const char *icon;   // chuỗi UTF-8 1 ký tự trong ICON_32
    const char *ten;    // tên chức năng
};

static const NutChucNang NUT[] = {
    /* N_KHONG        */ {"",             ""},
    /* N_QUAY_LAI     */ {"\xEE\x97\x84", "Quay lại"},          // arrow_back    U+E5C4
    /* N_XAC_NHAN     */ {"\xEE\x99\xA8", "Xác nhận"},          // check         U+E668
    /* N_QUAN_TRI     */ {"\xEF\x99\x90", "Quản trị"},          // shield_person U+F650
    /* N_NHAN_NGAN    */ {"\xEE\xA2\x90", "Nhận ngăn"},         // input         U+E890
    /* N_MO_TAM       */ {"\xEE\x9D\xBC", "Mở tạm"},            // door_open     U+E77C
    /* N_TRA_NGAN     */ {"\xEE\xAE\xBE", "Trả ngăn"},          // output        U+EBBE
    /* N_QUAN_LY_NGAN */ {"\xEE\xA6\xB0", "Quản lý ngăn"},      // grid_view     U+E9B0
    /* N_MA_MOI       */ {"\xEF\x81\x82", "Mã PIN mới"},        // password      U+F042
    /* N_MO_NGAN      */ {"\xEE\xA2\x98", "Mở ngăn"},           // lock_open     U+E898
    /* N_THU_HOI      */ {"\xEE\xBD\xA6", "Thu hồi"},           // person_remove U+EF66
    /* N_TIEP_TUC     */ {"\xEE\x99\xA8", "Tiếp tục"},          // check         U+E668
    /* N_CAU_HINH     */ {"\xEE\xA2\xB8", "Cấu hình"},          // settings      U+E8B8
    /* N_WIFI_MOI     */ {"\xEE\x98\xBE", "Wi-Fi mới"},         // wifi          U+E63E
};

// ===========================================================================
// B. Phần tử mà con trỏ (nutDangChon) có thể đứng
//    ESP chính chỉ gửi SỐ THỨ TỰ con trỏ (0, 1, 2...); bảng con trỏ của từng màn
//    bên dưới cho biết số đó ứng với phần tử nào trên màn.
// ===========================================================================
enum PhanTu : uint8_t {
    PT_NUT_TRAI = 0, PT_NUT_GIUA = 1, PT_NUT_PHAI = 2,   // 0..2 : 3 nút hàng dưới
    PT_O_MA_1   = 3,                                     // 3..8 : 6 ô mã
    PT_O_NGAN_1 = 9,                                     // 9..11: 3 ô ngăn
    PT_KHONG    = 0xFF
};

// Thứ tự con trỏ, PHẢI khớp số nút của từng màn bên fsm.c (soNutCuaMan)
static const uint8_t CT_PHAI[]      = {PT_NUT_PHAI};
static const uint8_t CT_TRAI[]      = {PT_NUT_TRAI};
static const uint8_t CT_TRAI_GIUA[] = {PT_NUT_TRAI, PT_NUT_GIUA};
static const uint8_t CT_BA_NUT[]    = {PT_NUT_TRAI, PT_NUT_GIUA, PT_NUT_PHAI};
static const uint8_t CT_NHAP_MA[]   = {PT_NUT_TRAI, PT_O_MA_1, PT_O_MA_1 + 1, PT_O_MA_1 + 2,
                                       PT_O_MA_1 + 3, PT_O_MA_1 + 4, PT_O_MA_1 + 5, PT_NUT_PHAI};
static const uint8_t CT_CHON_NGAN[] = {PT_NUT_TRAI, PT_O_NGAN_1, PT_O_NGAN_1 + 1, PT_O_NGAN_1 + 2};

// ===========================================================================
// C. Bảng mô tả từng màn: 3 nút + nút luôn tắt + thứ tự con trỏ + có nói tới ngăn k không
// ===========================================================================
struct ThongTinMan {
    NutId          nut[3];          // trái, giữa, phải
    uint8_t        tatSan;          // bit nút luôn vô hiệu (b0 trái, b1 giữa, b2 phải)
    const uint8_t *conTro;          // thứ tự con trỏ (NULL = màn không có con trỏ)
    uint8_t        soConTro;
    bool           noiToiNganK;     // tô ô ngăn k (CHECKED) ở cột ngăn
};

#define CT(mang) mang, sizeof(mang)

static const ThongTinMan MAN[SO_MAN_HINH] = {
    /* 00 KHOI_DONG   */ {{N_KHONG,    N_KHONG,        N_KHONG},    0, NULL, 0,          false},
    /* 01 CHINH       */ {{N_KHONG,    N_KHONG,        N_QUAN_TRI}, 0, CT(CT_PHAI),      false},
    /* 02 NGAN_MOI    */ {{N_QUAY_LAI, N_NHAN_NGAN,    N_KHONG},    0, CT(CT_TRAI_GIUA), true},
    /* 03 CHO_MO_CUA  */ {{N_QUAY_LAI, N_KHONG,        N_KHONG},    0, CT(CT_TRAI),      true},
    /* 04 CUA_DANG_MO */ {{N_KHONG,    N_KHONG,        N_KHONG},    0, NULL, 0,          true},
    /* 05 THONG_BAO   */ {{N_KHONG,    N_KHONG,        N_KHONG},    0, NULL, 0,          true},
    /* 06 THE_DA_DK   */ {{N_QUAY_LAI, N_MO_TAM,       N_TRA_NGAN}, 0, CT(CT_BA_NUT),    true},
    /* 07 NHAP_MA     */ {{N_QUAY_LAI, N_KHONG,        N_XAC_NHAN}, 0, CT(CT_NHAP_MA),   false},
    /* 08 QUAN_TRI    */ {{N_QUAY_LAI, N_QUAN_LY_NGAN, N_CAU_HINH}, 0, CT(CT_BA_NUT),    false},
    /* 09 CHON_NGAN   */ {{N_QUAY_LAI, N_KHONG,        N_KHONG},    0, CT(CT_CHON_NGAN), false},
    /* 10 QUAN_LY_NGAN*/ {{N_QUAY_LAI, N_MO_NGAN,      N_THU_HOI},  0, CT(CT_BA_NUT),    true},
    /* 11 WIFI_QR     */ {{N_QUAY_LAI, N_KHONG,        N_KHONG},    0, CT(CT_TRAI),      false},
    /* 12 MA_MOI_QR   */ {{N_QUAY_LAI, N_TIEP_TUC,     N_KHONG},    0, CT(CT_TRAI_GIUA), false},
    /* 13 MA_MOI_NHAP */ {{N_QUAY_LAI, N_KHONG,        N_XAC_NHAN}, 0, CT(CT_NHAP_MA),   false},
    /* 14 WEB         */ {{N_KHONG,    N_KHONG,        N_KHONG},    0, NULL, 0,          false},
    /* 15 CAU_HINH    */ {{N_QUAY_LAI, N_MA_MOI,       N_WIFI_MOI}, 0, CT(CT_BA_NUT),    false},
};

// ===========================================================================
// D. Hàm tiện ích: chỉ đổi khi giá trị khác -> không vẽ lại thừa
// ===========================================================================
static void datAn(lv_obj_t *obj, bool an) {
    if (an) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else    lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

static void datTrangThai(lv_obj_t *obj, lv_state_t st, bool bat) {
    if (bat) lv_obj_add_state(obj, st);       // LVGL tự bỏ qua nếu state không đổi
    else     lv_obj_remove_state(obj, st);
}

static void datChu(lv_obj_t *nhan, const char *chu) {
    if (strcmp(lv_label_get_text(nhan), chu) != 0) lv_label_set_text(nhan, chu);
}

static void datAnh(lv_obj_t *anh, const void *nguon) {
    if (lv_image_get_src(anh) != nguon) lv_image_set_src(anh, nguon);
}

// Bố cục màn QR (giống project mẫu): ẩn cột ngăn, QR nằm nửa phải, chữ + nút thu hẹp bên trái
//   +------------------------------+
//   | thanh trạng thái             |
//   | hướng dẫn       |            |
//   |                 |    QR      |
//   | [Quay lại]      |            |
//   +------------------------------+
// Chuỗi QR luôn ~70 byte -> mã 37x37 ô; mỗi ô 4 px -> 148 px.
static const int CANH_QR   = 148;
static const int VIEN_QR   = 4;     // viền trắng quanh QR (đặt trong EEZ) để điện thoại nhận ra mã trên nền tối
static const int LE        = 12;    // lề body (khớp EEZ)
static const int DINH_BODY = 24;    // body bắt đầu ngay dưới thanh trạng thái

static void datBoCucQR(bool laQR) {
    static bool dangQR = false;
    if (laQR == dangQR) return;                     // đã đúng bố cục -> không tính lại
    dangQR = laQR;
    int rongTrai = (320 - 2 * LE) - (CANH_QR + 2 * VIEN_QR) - LE;
    datAn(objects.qr_main, !laQR);
    datAn(objects.cont_slots, laQR);
    lv_obj_set_width(objects.row_mid, laQR ? rongTrai : lv_pct(100));
    lv_obj_set_width(objects.row_btn, laQR ? rongTrai : lv_pct(100));
}

// Các mảng con trỏ widget, lấy sau khi EEZ đã tạo màn (uiKhoiTao)
static lv_obj_t *nut[3], *iconNut[3];
static lv_obj_t *oMa[6], *chuMa[6];
static lv_obj_t *oNgan[3], *anhCua[3], *anhKhoa[3];

// ===========================================================================
// E. Khởi tạo: gom con trỏ widget + gắn hiệu ứng chuyển màu
// ===========================================================================
void uiKhoiTao() {
    lv_obj_t *n[3]  = {objects.btn_l, objects.btn_m, objects.btn_r};
    lv_obj_t *ni[3] = {objects.lbl_btn_l, objects.lbl_btn_m, objects.lbl_btn_r};
    lv_obj_t *om[6] = {objects.btn_d1, objects.btn_d2, objects.btn_d3,
                       objects.btn_d4, objects.btn_d5, objects.btn_d6};
    lv_obj_t *cm[6] = {objects.lbl_d1, objects.lbl_d2, objects.lbl_d3,
                       objects.lbl_d4, objects.lbl_d5, objects.lbl_d6};
    lv_obj_t *og[3] = {objects.slot_1, objects.slot_2, objects.slot_3};
    lv_obj_t *ac[3] = {objects.img_door_1, objects.img_door_2, objects.img_door_3};
    lv_obj_t *ak[3] = {objects.img_lock_1, objects.img_lock_2, objects.img_lock_3};
    memcpy(nut, n, sizeof n);     memcpy(iconNut, ni, sizeof ni);
    memcpy(oMa, om, sizeof om);   memcpy(chuMa, cm, sizeof cm);
    memcpy(oNgan, og, sizeof og); memcpy(anhCua, ac, sizeof ac); memcpy(anhKhoa, ak, sizeof ak);

    // Hiệu ứng: khi state đổi (vd. FOCUSED chuyển sang nút khác), màu nền, màu chữ,
    // độ dày viền không nhảy ngay mà chuyển dần trong 60 ms (ngắn để xoay không thấy trễ).
    static const lv_style_prop_t THUOC_TINH[] = {
        LV_STYLE_BG_COLOR, LV_STYLE_TEXT_COLOR, LV_STYLE_BORDER_COLOR,
        LV_STYLE_OUTLINE_WIDTH, (lv_style_prop_t)0      // 0 = kết thúc danh sách
    };
    static lv_style_transition_dsc_t chuyenMau;
    lv_style_transition_dsc_init(&chuyenMau, THUOC_TINH, lv_anim_path_ease_out, 60, 0, NULL);
    for (int i = 0; i < 3; i++) lv_obj_set_style_transition(nut[i], &chuyenMau, 0);
    for (int i = 0; i < 6; i++) lv_obj_set_style_transition(oMa[i], &chuyenMau, 0);
    for (int i = 0; i < 3; i++) lv_obj_set_style_transition(oNgan[i], &chuyenMau, 0);

    // Viền chọn ô ngăn: vẽ BÊN TRONG ô, dày 2 px (outline mặc định vẽ ra ngoài,
    // bị khung cha cont_slots cắt mất).
    for (int i = 0; i < 3; i++) {
        lv_obj_set_style_outline_width(oNgan[i], 2, LV_PART_MAIN | LV_STATE_FOCUSED);
        lv_obj_set_style_outline_pad(oNgan[i], -2, LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    // Icon cửa/khóa là ảnh một màu -> luôn tô lại (recolor 100%), màu đặt trong veCotNgan()
    for (int i = 0; i < 3; i++) {
        lv_obj_set_style_image_recolor_opa(anhCua[i],  LV_OPA_COVER, 0);
        lv_obj_set_style_image_recolor_opa(anhKhoa[i], LV_OPA_COVER, 0);
    }

    // QR: ra làm con trực tiếp của màn để đặt tọa độ tuyệt đối (xem datBoCucQR), cỡ cố định
    lv_obj_set_parent(objects.qr_main, objects.main);
    lv_obj_set_size(objects.qr_main, CANH_QR, CANH_QR);
    lv_qrcode_set_size(objects.qr_main, CANH_QR);           // tạo bộ đệm mới -> đặt lại 2 màu
    lv_qrcode_set_dark_color(objects.qr_main, lv_color_black());
    lv_qrcode_set_light_color(objects.qr_main, lv_color_white());
    lv_obj_set_pos(objects.qr_main, 320 - LE - VIEN_QR - CANH_QR, DINH_BODY + LE + (240 - DINH_BODY - 2 * LE - CANH_QR) / 2);
    datAn(objects.qr_main, true);
    // body xếp cột; khi thu hẹp row_mid / row_btn ở màn QR, giữ cột bám lề trái (không bị đẩy vào giữa đè QR)
    lv_obj_set_style_flex_track_place(objects.body, LV_FLEX_ALIGN_START, 0);
}

// ===========================================================================
// F. (2) Hàng nút
// ===========================================================================
// Trả về tên nút đang được chọn (để làm dòng gợi ý), "" nếu không có.
// Nút cần servo (mở ngăn)
static bool laNutMoNgan(NutId n) {
    return n == N_NHAN_NGAN || n == N_MO_TAM || n == N_TRA_NGAN || n == N_MO_NGAN;
}

static const char *veHangNut(const ThongTinMan &m, uint8_t tieuDiem, bool laQR, bool coAdapter) {
    const char *tenDangChon = "";
    for (int i = 0; i < 3; i++) {
        bool coNut = m.nut[i] != N_KHONG;
        bool tat = (m.tatSan & (1 << i)) || (!coAdapter && laNutMoNgan(m.nut[i]));   // chạy pin: tắt nút mở ngăn
        datTrangThai(nut[i], LV_STATE_USER_2, !coNut);                   // không có -> trong suốt
        datAn(nut[i], !coNut && laQR);              // màn QR hàng nút hẹp: bỏ nút không dùng cho nút còn lại rộng ra
        datTrangThai(nut[i], LV_STATE_DISABLED, coNut && tat);
        if (coNut) {
            datChu(iconNut[i], NUT[m.nut[i]].icon);
            if (tieuDiem == PT_NUT_TRAI + i) tenDangChon = NUT[m.nut[i]].ten;
        }
    }
    return tenDangChon;
}

// ===========================================================================
// G. (3) Vùng chữ - nội dung theo luong_giao_dien.txt
//    Mọi ký tự phải có trong font VN_18 / VN_24 (chữ Việt, ASCII, · … ›).
// ===========================================================================
static void soanChuThongBao(const TrangThaiHeThong &tt, unsigned k, char *td, char *mt, size_t n) {
    switch (tt.thongBao) {
    case TB_TU_DAY:
        snprintf(td, n, "Tủ đã hết ngăn");           snprintf(mt, n, "Vui lòng thử lại sau"); break;
    case TB_DA_GUI:
        snprintf(td, n, "Đã khóa ngăn %u", k);      snprintf(mt, n, "Ngăn %u đã được gán cho thẻ này", k); break;
    case TB_MO_TAM:
        snprintf(td, n, "Đã khóa ngăn %u", k);      snprintf(mt, n, "Ngăn vẫn được giữ cho thẻ này"); break;
    case TB_DA_TRA:
        snprintf(td, n, "Đã trả ngăn %u", k);       snprintf(mt, n, "Cảm ơn quý khách"); break;
    case TB_HET_GIO:
        snprintf(td, n, "Đã khóa lại ngăn %u", k);  snprintf(mt, n, "Cửa không được mở trong thời gian chờ"); break;
    case TB_SAI_MA:
        snprintf(td, n, "Sai mã quản trị");         snprintf(mt, n, "Vui lòng thử lại"); break;
    case TB_QUAN_TRI_DA_KHOA:
        snprintf(td, n, "Đã khóa ngăn %u", k);      snprintf(mt, n, "Chủ ngăn giữ nguyên"); break;
    case TB_DA_THU_HOI:
        snprintf(td, n, "Đã thu hồi ngăn %u", k);   snprintf(mt, n, "Ngăn %u đã trống", k); break;
    case TB_DA_LUU_MA:
        snprintf(td, n, "Đã lưu mã mới");           snprintf(mt, n, "Dùng mã trên ứng dụng cho lần sau"); break;
    case TB_DA_KET_NOI_WIFI:
        snprintf(td, n, "Đã kết nối Wi-Fi");        snprintf(mt, n, "Đồng hồ sẽ tự cập nhật"); break;
    }
}

static void soanChu(const TrangThaiHeThong &tt, char *td, char *mt, size_t n) {   // td, mt đều dài n byte
    unsigned k = tt.nganDangThaoTac + 1;                    // hiển thị 1..3
    td[0] = mt[0] = '\0';
    switch (tt.manHinh) {
    case MAN_KHOI_DONG:
        snprintf(td, n, "Đang khởi động");          snprintf(mt, n, "Vui lòng chờ"); break;
    case MAN_CHINH:
        snprintf(td, n, "Tủ gửi đồ");
        snprintf(mt, n, "%s", tt.coNguonAdapter ? "Vui lòng chạm thẻ để bắt đầu" : "Đang mất điện\nTạm ngưng mở ngăn");
        break;
    case MAN_NGAN_MOI:
        snprintf(td, n, "Thẻ chưa đăng ký");
        if (tt.coNguonAdapter) snprintf(mt, n, "Vui lòng nhận ngăn %u trong %u giây", k, tt.soGiayConLai);
        else                   snprintf(mt, n, "Đang mất điện\nChưa nhận ngăn được");      // chạy pin: nút mở ngăn bị tắt
        break;
    case MAN_CHO_MO_CUA:
        snprintf(td, n, "Ngăn %u đã mở khóa", k);
        snprintf(mt, n, "Vui lòng mở cửa trong %u giây", tt.soGiayConLai); break;
    case MAN_CUA_DANG_MO:
        snprintf(td, n, "Cửa ngăn %u đang mở", k);  snprintf(mt, n, "Vui lòng đóng cửa sau khi xong"); break;
    case MAN_THONG_BAO:
        soanChuThongBao(tt, k, td, mt, n); break;
    case MAN_THE_DA_DK:
        snprintf(td, n, "Ngăn %u", k);
        if (tt.coNguonAdapter) snprintf(mt, n, "Mở tạm: giữ ngăn\nTrả ngăn: kết thúc sử dụng");
        else                   snprintf(mt, n, "Đang mất điện\nTạm ngưng mở ngăn");
        break;
    case MAN_NHAP_MA:
        snprintf(td, n, "Nhập mã quản trị");        break;      // mô tả = 6 ô mã
    case MAN_MA_MOI_QR:                             // màn QR không có tiêu đề, chỉ có hướng dẫn
        snprintf(mt, n, "Quét bằng ứng dụng xác thực, sau đó nhập mã\nCòn %u giây", tt.soGiayConLai); break;
    case MAN_MA_MOI_NHAP:
        snprintf(td, n, "Xác nhận mã mới");         break;      // mô tả = 6 ô mã
    case MAN_QUAN_TRI:                              // có IP: hiện địa chỉ trang web quản trị
        snprintf(td, n, "Quản trị");
        if (tt.ip[0]) snprintf(mt, n, "Quản trị qua web:\n%u.%u.%u.%u/quantri", tt.ip[0], tt.ip[1], tt.ip[2], tt.ip[3]);
        else          snprintf(mt, n, "Quản lý ngăn\nCấu hình mã PIN, Wi-Fi");
        break;
    case MAN_CAU_HINH:
        snprintf(td, n, "Cấu hình");                snprintf(mt, n, "Đổi mã PIN quản trị\nĐổi Wi-Fi của tủ"); break;
    case MAN_WEB:
        snprintf(td, n, "Đang quản trị qua web");
        snprintf(mt, n, "Tủ tạm ngưng sử dụng\nTự thoát sau %u giây", tt.soGiayConLai); break;
    case MAN_CHON_NGAN:
        snprintf(td, n, "Chọn ngăn");               snprintf(mt, n, "Xoay để chọn ngăn cần quản lý"); break;
    case MAN_QUAN_LY_NGAN: {
        bool coChu = tt.nganDangThaoTac < 3 && tt.nganDaLienKet[tt.nganDangThaoTac];
        snprintf(td, n, "Ngăn %u", k);              snprintf(mt, n, "%s", coChu ? "Có chủ" : "Đang trống");
        break;
    }
    case MAN_WIFI_QR: {                             // màn QR không có tiêu đề, chỉ có hướng dẫn
        // thứ tự theo CAP_... trong BackEnd/main/su_kien.h
        static const char *const BUOC_CAP[] = {
            "Quét bằng ứng dụng ESP BLE Provisioning",  // 0 chờ điện thoại
            "Sai mật khẩu, hãy gửi lại",                // 1
            "Không thấy mạng, hãy gửi lại",             // 2
            "Điện thoại đã kết nối, hãy chọn Wi-Fi",    // 3
            "Sai mã QR, hãy quét lại",                  // 4 quét QR cũ
            "Đang vào Wi-Fi…",                          // 5
            "Đã vào Wi-Fi, chờ điện thoại xác nhận",    // 6
            "Điện thoại đã ngắt, hãy quét lại QR",      // 7
        };
        const char *buoc = tt.trangThaiCap < 8 ? BUOC_CAP[tt.trangThaiCap] : BUOC_CAP[0];
        snprintf(mt, n, "%s\nCòn %u giây", buoc, tt.soGiayConLai);
        break;
    }

    }
}

// 6 ô mã: ô đang sửa hiện số thật, ô đã nhập khác hiện '*', ô chưa nhập hiện '_'
static void veOMa(const TrangThaiHeThong &tt, uint8_t tieuDiem) {
    for (int i = 0; i < SO_O_MA; i++) {
        bool dangSuaONay = tt.dangSuaO && tieuDiem == PT_O_MA_1 + i;
        char c[2] = "_";
        if (tt.maDangNhap[i] <= 9) c[0] = dangSuaONay ? (char)('0' + tt.maDangNhap[i]) : '*';
        datChu(chuMa[i], c);
        datTrangThai(oMa[i], LV_STATE_EDITED, dangSuaONay);
    }
}

// Dòng gợi ý: "› <tên phần tử đang chọn>". Chuỗi rỗng -> ẩn.
static void datGoiY(const char *ten) {
    static char buf[64];
    if (ten[0] == '\0') { datAn(objects.lbl_hint, true); return; }
    snprintf(buf, sizeof buf, "› %s", ten);
    datChu(objects.lbl_hint, buf);
    datAn(objects.lbl_hint, false);
}

static void veVungChu(const TrangThaiHeThong &tt, uint8_t tieuDiem, const char *tenNut) {
    char td[96], mt[96];
    soanChu(tt, td, mt, sizeof mt);

    bool laNhapMa = tt.manHinh == MAN_NHAP_MA || tt.manHinh == MAN_MA_MOI_NHAP;
    bool laQR     = tt.manHinh == MAN_WIFI_QR || tt.manHinh == MAN_MA_MOI_QR;
    datBoCucQR(laQR);
    datAn(objects.lbl_title, laQR);
    datAn(objects.lbl_desc, laNhapMa);              // màn nhập mã: 6 ô mã thay cho dòng mô tả
    datAn(objects.cont_code, !laNhapMa);
    datChu(objects.lbl_title, td);
    datChu(objects.lbl_desc, mt);
    if (laNhapMa) veOMa(tt, tieuDiem);

    char tam[16];
    const char *goiY = tenNut;
    if (laNhapMa || laQR) {
        goiY = "";                                  // nhập mã / QR: hết chỗ, ẩn
    } else if (tieuDiem >= PT_O_NGAN_1 && tieuDiem < PT_O_NGAN_1 + 3) {
        snprintf(tam, sizeof tam, "Ngăn %u", tieuDiem - PT_O_NGAN_1 + 1);
        goiY = tam;                                 // đang chọn ô ngăn
    }
    datGoiY(goiY);
}

// ===========================================================================
// H. (4) Cột 3 ô ngăn: liên kết -> màu ô, cửa -> icon thư mục, servo -> icon khóa
// ===========================================================================
// Màu chữ EEZ đặt cho ô ngăn ở một state (đọc style cục bộ để ra đúng màu đích,
// không bị giá trị đang chuyển dần của hiệu ứng 60 ms làm lệch).
static lv_color_t mauChuCuaO(lv_obj_t *o, lv_state_t st) {
    lv_style_value_t v;
    if (lv_obj_get_local_style_prop(o, LV_STYLE_TEXT_COLOR, &v, LV_PART_MAIN | st) == LV_STYLE_RES_FOUND)
        return v.color;
    if (lv_obj_get_local_style_prop(o, LV_STYLE_TEXT_COLOR, &v, LV_PART_MAIN | LV_STATE_DEFAULT) == LV_STYLE_RES_FOUND)
        return v.color;
    return lv_color_black();
}

// Tô 2 icon của ô i cùng màu với số thứ tự ngăn
static void toIconNgan(int i, lv_state_t st) {
    lv_color_t mau = mauChuCuaO(oNgan[i], st);
    lv_obj_t *anh[2] = {anhCua[i], anhKhoa[i]};
    for (lv_obj_t *a : anh)
        if (!lv_color_eq(lv_obj_get_style_image_recolor(a, LV_PART_MAIN), mau))
            lv_obj_set_style_image_recolor(a, mau, 0);
}

static void veCotNgan(const TrangThaiHeThong &tt, const ThongTinMan &m) {
    // Thông báo tủ đầy / sai mã / Wi-Fi không nói tới ngăn nào
    bool khongCoNgan = tt.thongBao == TB_TU_DAY || tt.thongBao == TB_SAI_MA || tt.thongBao >= TB_DA_KET_NOI_WIFI;
    bool coNganK = m.noiToiNganK && !(tt.manHinh == MAN_THONG_BAO && khongCoNgan);
    for (int i = 0; i < 3; i++) {
        datAnh(anhCua[i],  tt.nganDangMo[i]   ? &img_slot_folder_open : &img_slot_folder);
        datAnh(anhKhoa[i], tt.nganDangKhoa[i] ? &img_slot_lock        : &img_slot_lock_open_right);
        // CHECKED (ngăn k) ưu tiên hơn USER_1 (đã liên kết): LVGL xếp USER_1 cao hơn
        // CHECKED nên phải tự tắt USER_1 khi ngăn đang được nói tới.
        bool dangNoiToi = coNganK && tt.nganDangThaoTac == i;
        bool daLienKet  = !dangNoiToi && tt.nganDaLienKet[i];
        datTrangThai(oNgan[i], LV_STATE_CHECKED, dangNoiToi);
        datTrangThai(oNgan[i], LV_STATE_USER_1, daLienKet);
        toIconNgan(i, dangNoiToi ? LV_STATE_CHECKED : daLienKet ? LV_STATE_USER_1 : LV_STATE_DEFAULT);
    }
}

// ===========================================================================
// I. (5) Thanh trạng thái: nguồn, Wi-Fi, giờ
// ===========================================================================
static void veThanhTrangThai(const TrangThaiHeThong &tt) {
    datAnh(objects.img_power, tt.coNguonAdapter ? &img_sb_battery_android_frame_bolt
                                                : &img_sb_battery_android_frame_full);
    // trangThaiMang: 0 mất Wi-Fi, 1 có Wi-Fi chưa có giờ, 2 đủ
    const void *anhWifi[3] = {&img_sb_wifi_off, &img_sb_wifi_question, &img_sb_wifi};
    datAnh(objects.img_wifi, anhWifi[tt.trangThaiMang < 3 ? tt.trangThaiMang : 0]);

    char gio[24] = "--:--";
    if (tt.gio != 0xFF) snprintf(gio, sizeof gio, "%02u:%02u  %02u/%02u/%u",
                                 tt.gio, tt.phut, tt.ngay, tt.thang, 2000u + tt.nam);
    datChu(objects.lbl_datetime, gio);
}

// ===========================================================================
// J. (6) Tiêu điểm: bật FOCUSED đúng 1 phần tử, tắt ở mọi phần tử khác
// ===========================================================================
static void datTieuDiem(uint8_t tieuDiem) {
    for (int i = 0; i < 3; i++) datTrangThai(nut[i],   LV_STATE_FOCUSED, tieuDiem == PT_NUT_TRAI + i);
    for (int i = 0; i < 6; i++) datTrangThai(oMa[i],   LV_STATE_FOCUSED, tieuDiem == PT_O_MA_1 + i);
    for (int i = 0; i < 3; i++) datTrangThai(oNgan[i], LV_STATE_FOCUSED, tieuDiem == PT_O_NGAN_1 + i);
}

// ===========================================================================
// K. Hàm chính
// ===========================================================================
void uiApDungTrangThai(const TrangThaiHeThong &tt) {
    if (tt.manHinh >= SO_MAN_HINH) return;          // màn lạ -> bỏ qua
    const ThongTinMan &m = MAN[tt.manHinh];

    // Số thứ tự con trỏ -> phần tử trên màn
    uint8_t tieuDiem = (tt.nutDangChon < m.soConTro) ? m.conTro[tt.nutDangChon] : (uint8_t)PT_KHONG;

    bool laQR = tt.manHinh == MAN_WIFI_QR || tt.manHinh == MAN_MA_MOI_QR;
    const char *tenNut = veHangNut(m, tieuDiem, laQR, tt.coNguonAdapter);
    veVungChu(tt, tieuDiem, tenNut);
    veCotNgan(tt, m);
    veThanhTrangThai(tt);
    datTieuDiem(tieuDiem);
}

void uiHienThongBao(const char *tieuDe, const char *moTa) {
    for (int i = 0; i < 3; i++) {                   // không nút nào
        datTrangThai(nut[i], LV_STATE_USER_2, true);
        datTrangThai(nut[i], LV_STATE_DISABLED, false);
        datAn(nut[i], false);
    }
    datTieuDiem(PT_KHONG);

    datBoCucQR(false);
    datAn(objects.cont_code, true);
    datAn(objects.lbl_title, false);
    datAn(objects.lbl_desc, false);
    datChu(objects.lbl_title, tieuDe);
    datChu(objects.lbl_desc, moTa);
    datGoiY("");

    // Dữ liệu cũ không còn tin cậy: ô ngăn về mặc định
    datChu(objects.lbl_datetime, "--:--");
    datAnh(objects.img_wifi, &img_sb_wifi_off);
    for (int i = 0; i < 3; i++) {
        datTrangThai(oNgan[i], LV_STATE_CHECKED, false);
        datTrangThai(oNgan[i], LV_STATE_USER_1, false);
        datAnh(anhCua[i], &img_slot_folder);
        datAnh(anhKhoa[i], &img_slot_lock);
        toIconNgan(i, LV_STATE_DEFAULT);
    }
}

void uiApDungQR(const char *chuoi) {
    static char daVe[160] = "";
    if (strcmp(chuoi, daVe) == 0) return;           // QR gửi kèm mỗi 250 ms: trùng thì khỏi vẽ lại
    snprintf(daVe, sizeof daVe, "%s", chuoi);
    lv_qrcode_update(objects.qr_main, chuoi, strlen(chuoi));
}
