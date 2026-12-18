#include "fsm/fsm.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "portmacro.h"
#include "su_kien.h"
#include "states_transfer.h"
#include "pn532/pn532.h"
#include "cong_tac/cong_tac.h"
#include "mang/mang.h"
#include "totp/totp.h"
#include "log_web/log_web.h"
#include "esp_attr.h"
#include "esp_sleep.h"
#include "driver/gpio.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

// =====================================================================
// 1. HẰNG SỐ
// =====================================================================
#define SO_NGAN     3
#define SO_MAN_HINH 16
#define MUC_CUA_MO  0       // mức công tắc khi cửa MỞ: đóng = 1, mở = 0
// Thời gian chờ (ms), chia theo việc người dùng đang làm:
#define TG_THONG_BAO        3000    // đọc thông báo
#define TG_CHON             15000   // chọn nút / mở cửa sau khi mở khóa
#define TG_NHAP_MA          30000   // nhập 6 số
#define TG_QUET_QR          180000  // lấy điện thoại, mở app, quét QR
#define TG_WEB              30000   // quản trị web không thao tác chừng này thì tự đăng xuất
#define THOI_GIAN_CHO_NGU   30000   // chạy pin, đứng yên ở MÀN CHÍNH chừng này thì deep sleep
#define THOI_GIAN_KHOA_SAU_DONG 3000    // ms: ngăn mở lúc khởi động, cửa đóng yên đủ lâu thì tự khóa
#define VI_TRI_XAC_NHAN 7       // màn NHẬP MÃ: con trỏ 0 = Quay lại, 1..6 = ô mã, 7 = Xác nhận

// =====================================================================
// 2. KIỂU DỮ LIỆU
// =====================================================================
// Các màn hình, đánh số theo luong_giao_dien.txt
typedef enum {
    MAN_KHOI_DONG,          MAN_CHINH,      MAN_NGAN_MOI,   MAN_CHO_MO_CUA,
    MAN_CUA_DANG_MO,        MAN_THONG_BAO,  MAN_THE_DA_DK,
    MAN_NHAP_MA,            MAN_QUAN_TRI,   MAN_CHON_NGAN,  MAN_QUAN_LY_NGAN,
    MAN_WIFI_QR,            MAN_MA_MOI_QR,  MAN_MA_MOI_NHAP,
    MAN_WEB,                // quản trị đang dùng web, tủ tạm ngưng
    MAN_CAU_HINH,           // quản trị -> cấu hình: mã PIN mới, Wi-Fi mới
} ManHinh;

// Trường hợp hiển thị ở màn THÔNG BÁO
typedef enum {
    TB_TU_DAY,      // tủ đầy
    TB_DA_GUI,      // đã gửi
    TB_MO_TAM,      // mở tạm
    TB_DA_TRA,      // đã trả
    TB_HET_GIO,     // hết giờ
    TB_SAI_MA,              // sai mã quản trị
    TB_QUAN_TRI_DA_KHOA,    // quản trị mở ngăn xong, đã khóa lại
    TB_DA_THU_HOI,          // quản trị thu hồi ngăn
    TB_DA_KET_NOI_WIFI,     // cấp Wi-Fi xong (giờ SNTP tự lấy sau, icon wifi báo)
    TB_DA_LUU_MA,           // đã lưu mã quản trị mới (TOTP)
} ThongBao;

// Lý do ngăn được mở khóa (vào màn CHỜ MỞ CỬA)
typedef enum {
    LY_DO_GUI_DO,   // Gửi đồ
    LY_DO_MO_TAM,   // Mở tạm
    LY_DO_TRA_NGAN, // Trả ngăn
    LY_DO_QUAN_TRI, // Quản trị mở ngăn
    LY_DO_WEB,      // Quản trị mở ngăn từ web
} LyDoMoNgan;

// =====================================================================
// 3. THUỘC TÍNH CỦA TỪNG MÀN (chỉ số = màn, màn không ghi = 0)
// =====================================================================
static const uint8_t soNutCuaMan [SO_MAN_HINH] = {
    [MAN_CHINH] = 1, [MAN_NGAN_MOI] = 2, [MAN_CHO_MO_CUA] = 1, [MAN_THE_DA_DK] = 3,
    [MAN_NHAP_MA] = 8,          // [Quay lại] [ô1..ô6] [Xác nhận]
    [MAN_QUAN_TRI] = 3, [MAN_CHON_NGAN] = 4, [MAN_QUAN_LY_NGAN] = 3,     // CHỌN NGĂN: [Quay lại] [ô ngăn 1..3]
    [MAN_CAU_HINH] = 3,         // [Quay lại] [Mã PIN mới] [Wi-Fi mới]
    [MAN_WIFI_QR] = 1,          // [Quay lại]
    [MAN_MA_MOI_QR] = 2,        // [Quay lại] [Tiếp tục]
    [MAN_MA_MOI_NHAP] = 8,      // [Quay lại] [ô1..ô6] [Xác nhận]
};

static const uint32_t thoiGianChoCuaMan [SO_MAN_HINH] = {
    [MAN_THONG_BAO] = TG_THONG_BAO,
    [MAN_NGAN_MOI]  = TG_CHON,      [MAN_CHO_MO_CUA] = TG_CHON,     [MAN_THE_DA_DK] = TG_CHON,
    [MAN_QUAN_TRI]  = TG_CHON,      [MAN_CHON_NGAN]  = TG_CHON,     [MAN_QUAN_LY_NGAN] = TG_CHON,
    [MAN_NHAP_MA]   = TG_NHAP_MA,   [MAN_MA_MOI_NHAP] = TG_NHAP_MA,
    [MAN_WIFI_QR]   = TG_QUET_QR,   [MAN_MA_MOI_QR]  = TG_QUET_QR,
    [MAN_WEB]       = TG_WEB,
    [MAN_CAU_HINH]  = TG_CHON,
};

// =====================================================================
// 4. DỮ LIỆU FSM GIỮ
// =====================================================================
static QueueHandle_t hangDoiSuKien;

// Màn hình
static ManHinh manHinh = MAN_KHOI_DONG;
static int8_t nutDangChon = 0;                     // Nút đang chọn trên màn hình
static TickType_t thoiDiemVaoMan;                  // mốc lúc vào màn / thao tác cuối

// Ngăn và thẻ
// RTC_DATA_ATTR: giữ qua deep sleep; cấp điện lại thì về toàn 0 = mọi ngăn trống
static RTC_DATA_ATTR uint8_t UIDCuaNgan [SO_NGAN] [DO_DAI_UID] = {};     // UID chủ của từng ngăn; toàn 0 = ngăn trống
static const uint8_t UIDCuaNganTrong [DO_DAI_UID] = {};    // UID toàn 0: dấu hiệu ngăn trống
static RTC_DATA_ATTR time_t thoiDiemLienKet [SO_NGAN];    // lúc thẻ nhận ngăn (web xem)
static uint8_t UIDDangThaoTac [DO_DAI_UID] = {};            // UID của thẻ đang thao tác (4 byte)
static int8_t nganDangThaoTac;                     // Biến lưu trạng thái đang thao tác với ngăn nào
static LyDoMoNgan lyDoMoNgan;
static ThongBao thongBao;

// Cửa
static bool nganDangMo [SO_NGAN];                  // ĐẦU VÀO: cửa Open/Close thực tế, cập nhật từ mọi sự kiện NGAN

// Nguồn và ngủ
static bool coNguonAdapter;                        // true = có adapter, false = đang chạy pin

// Quản trị
static const uint8_t MA_QUAN_TRI [SO_O_MA] = {0, 0, 0, 0, 0, 0};   // mã quản trị khi chưa tạo mã TOTP
static RTC_DATA_ATTR uint8_t secretQuanTri [DO_DAI_SECRET];         // khóa TOTP đã lưu (giữ qua deep sleep)
static RTC_DATA_ATTR bool coSecretQuanTri;                          // false: chưa tạo -> mã là 000000
static uint8_t secretMoi [DO_DAI_SECRET];          // khóa đang tạo ở màn MÃ MỚI, chưa lưu
static char chuoiQRMaMoi [96];                     // otpauth://... của secretMoi
static uint8_t maDangNhap [SO_O_MA];               // 6 số đang nhập ở màn NHẬP MÃ
static bool dangSuaO;                              // màn nhập mã: true = đang giữ nút ở một ô, xoay là đổi số

// Web
static bool dangQuanTriWeb;                        // web đã đăng nhập, chưa đăng xuất / hết giờ

// Mạng
static uint8_t trangThaiCap;                       // màn WIFI QR: điện thoại đang tới bước nào (CAP_...)
static bool capWifiTuQuanTri;                      // màn WIFI QR vào từ CẤU HÌNH (quay về CẤU HÌNH) hay từ MÀN CHÍNH

// Servo
static bool nganDangKhoa [SO_NGAN];                // ĐẦU RA: servo Lock/Unlock, chỉ khoaNgan() ghi; khởi động theo cửa
static bool canKhoaSauKhoiDong [SO_NGAN];          // ngăn mở cửa lúc khởi động: chờ cửa đóng yên đủ 3 s thì tự khóa
static TickType_t thoiDiemDongCua [SO_NGAN];       // lúc cửa ngăn i chuyển sang đóng

// =====================================================================
// 5. HÀM BỔ TRỢ
// =====================================================================
// Trả về chỉ số ngăn 0..2, hoặc -1 nếu UID chưa liên kết ngăn nào.
static int8_t timNganLienKetVoiUID (const uint8_t UID[]) {
    for (uint8_t i = 0; i < SO_NGAN; i++) {
        if (memcmp(UIDCuaNgan[i], UID, DO_DAI_UID) == 0) return i;
    }
    return -1;
}

// Tra cứu: tìm ngăn trống đầu tiên (ngăn có UID toàn 0).
// Trả về chỉ số ngăn 0..2, hoặc -1 nếu tủ đầy.
static int8_t timNganTrong () {
    return timNganLienKetVoiUID(UIDCuaNganTrong);
}

// Khóa / mở khóa servo của một ngăn: khoa = true là khóa, false là mở khóa.
// Ghi nganDangKhoa (gửi nguyên sang ESP phụ) và in log.
static void khoaNgan (int8_t ngan, bool khoa) {
    nganDangKhoa[ngan] = khoa;
    canKhoaSauKhoiDong[ngan] = false;               // luồng thao tác đã nắm ngăn này
    inLog("Servo ngan %d: %s\n", ngan + 1, khoa ? "KHOA" : "MO KHOA");
}

// =====================================================================
// 6. ĐIỀU KIỆN (chỉ đọc, không sửa biến nào)
// =====================================================================
static bool dieuKienLuonDung (SuKien* suKien) {
    return true;
}

// ---- Nút đang chọn ----
static bool dangChonNutTrai (SuKien* suKien) {
    return nutDangChon == 0;
}

static bool dangChonNutGiua (SuKien* suKien) {
    return nutDangChon == 1;
}

static bool dangChonNutPhai (SuKien* suKien) {
    return nutDangChon == 2;
}

// ---- Thẻ ----
// [ĐIỀU KIỆN] Thẻ vừa quét đã liên kết với một ngăn chưa. Chỉ đọc, không sửa biến nào.
static bool laUIDDaLienKet (SuKien* suKien) {
    return timNganLienKetVoiUID(suKien->giaTriTheUID) >= 0;
}
// [ĐIỀU KIỆN] Tủ còn ngăn trống không. Chỉ đọc, không sửa biến nào.
static bool conNganTrong (SuKien* suKien) {
    return timNganTrong() >=0;
}

// ---- Cửa ----
// [ĐIỀU KIỆN] Cửa của ngăn đang thao tác vừa mở. (soNgan trong sự kiện là 1..3)
static bool laCuaNganDangThaoTacMo (SuKien* suKien) {
    return suKien->soNgan == nganDangThaoTac + 1 && suKien->giaTriDongMo == MUC_CUA_MO;
}

// [ĐIỀU KIỆN] Cửa của ngăn đang thao tác vừa đóng.
static bool laCuaNganDangThaoTacDong (SuKien* suKien) {
    return suKien->soNgan == nganDangThaoTac + 1 && suKien->giaTriDongMo != MUC_CUA_MO;
}

// [ĐIỀU KIỆN] Cửa của ngăn đang thao tác đang đóng (đọc trạng thái cửa, không đọc sự kiện).
static bool cuaNganDangThaoTacDangDong (SuKien* suKien) {
    return !nganDangMo[nganDangThaoTac];
}

// ---- Nguồn: chạy pin thì servo không có điện -> vẫn quét thẻ, chỉ khóa nút mở ngăn ----
// [ĐIỀU KIỆN] Nút mở ngăn chỉ nhận khi có adapter.
static bool dangChonNutGiuaVaCoAdapter (SuKien* suKien) {
    return dangChonNutGiua(suKien) && coNguonAdapter;
}

static bool dangChonNutPhaiVaCoAdapter (SuKien* suKien) {
    return dangChonNutPhai(suKien) && coNguonAdapter;
}

// ---- Quản trị ----
// [ĐIỀU KIỆN] Màn nhập mã: con trỏ ở Xác nhận và đã nhập đủ 6 ô (đặt sau lệnh mã đúng -> nghĩa là mã sai).
static bool dangChonXacNhanVaDaNhapDu (SuKien* suKien) {
    return nutDangChon == VI_TRI_XAC_NHAN && memchr(maDangNhap, O_CHUA_NHAP, SO_O_MA) == NULL;
}

// [ĐIỀU KIỆN] Màn NHẬP MÃ: nhập đủ và đúng mã quản trị (chưa tạo mã TOTP thì là 000000).
static bool dangChonXacNhanVaMaDung (SuKien* suKien) {
    return dangChonXacNhanVaDaNhapDu(suKien) && kiemTraMaQuanTri(maDangNhap);
}

// [ĐIỀU KIỆN] Màn XÁC NHẬN MÃ MỚI: nhập đủ và khớp mã app đang hiện cho khóa mới.
static bool dangChonXacNhanVaMaMoiDung (SuKien* suKien) {
    return dangChonXacNhanVaDaNhapDu(suKien) && kiemTraTOTP(secretMoi, maDangNhap);
}

// [ĐIỀU KIỆN] Màn NHẬP MÃ: con trỏ ở một trong 6 ô mã.
static bool dangChonOMa (SuKien* suKien) {
    return nutDangChon >= 1 && nutDangChon <= SO_O_MA;
}

// [ĐIỀU KIỆN] Màn CHỌN NGĂN: con trỏ ở một trong 3 ô ngăn.
static bool dangChonONgan (SuKien* suKien) {
    return nutDangChon >= 1 && nutDangChon <= SO_NGAN;
}

// [ĐIỀU KIỆN] Quản trị đang mở ngăn (để Quay lại / hết giờ trở về màn QUẢN TRỊ).
static bool laQuanTriMoNgan (SuKien* suKien) {
    return lyDoMoNgan == LY_DO_QUAN_TRI;
}

static bool laQuanTriMoNganVaChonNutTrai (SuKien* suKien) {
    return laQuanTriMoNgan(suKien) && dangChonNutTrai(suKien);
}

// [ĐIỀU KIỆN] Thông báo đang hiện là kết quả thao tác của quản trị (để quay về màn QUẢN TRỊ).
static bool laThongBaoCuaQuanTri (SuKien* suKien) {
    return thongBao == TB_QUAN_TRI_DA_KHOA || thongBao == TB_DA_THU_HOI ||
           (thongBao == TB_HET_GIO && laQuanTriMoNgan(suKien));
}

// [ĐIỀU KIỆN] Thông báo của quản trị và cửa ngăn đang thao tác đang đóng (khóa rồi về QUẢN TRỊ).
static bool laThongBaoCuaQuanTriVaCuaDong (SuKien* suKien) {
    return laThongBaoCuaQuanTri(suKien) && cuaNganDangThaoTacDangDong(suKien);
}

// ---- Web ----
// [ĐIỀU KIỆN] Ngăn đang mở do lệnh từ web (Quay lại / xong thì về màn WEB).
static bool laWebMoNgan (SuKien* suKien) {
    return lyDoMoNgan == LY_DO_WEB;
}

static bool laWebMoNganVaChonNutTrai (SuKien* suKien) {
    return laWebMoNgan(suKien) && dangChonNutTrai(suKien);
}

// [ĐIỀU KIỆN] Thông báo kết quả mở ngăn từ web và cửa đã đóng (khóa rồi về màn WEB).
static bool laThongBaoCuaWebVaCuaDong (SuKien* suKien) {
    return lyDoMoNgan == LY_DO_WEB && (thongBao == TB_QUAN_TRI_DA_KHOA || thongBao == TB_HET_GIO) &&
           cuaNganDangThaoTacDangDong(suKien);
}

static bool coAdapter (SuKien* suKien) {
    return coNguonAdapter;
}

// ---- Mạng ----
// [ĐIỀU KIỆN] Có Wi-Fi và giờ SNTP còn mới -> Quản trị đi nhập mã; không thì đi cấp Wi-Fi.
static bool laMangDu (SuKien* suKien) {
    return layTrangThaiMang() == MANG_DU;
}

// [ĐIỀU KIỆN] Thông báo đã lưu mã mới (quay về QUẢN TRỊ, không đụng ngăn).
static bool laThongBaoMaMoi (SuKien* suKien) {
    return thongBao == TB_DA_LUU_MA;
}

// [ĐIỀU KIỆN] Thông báo đang hiện là kết quả cấp Wi-Fi (không dính tới ngăn nào).
static bool laThongBaoMang (SuKien* suKien) {
    return thongBao == TB_DA_KET_NOI_WIFI;
}

// [ĐIỀU KIỆN] Màn WIFI QR vào từ CẤU HÌNH của quản trị và đang chọn Quay lại.
static bool laCapWifiTuQuanTriVaChonNutTrai (SuKien* suKien) {
    return capWifiTuQuanTri && dangChonNutTrai(suKien);
}

static bool laThongBaoMangTuQuanTri (SuKien* suKien) {
    return laThongBaoMang(suKien) && capWifiTuQuanTri;
}

// =====================================================================
// 7. HÀNH ĐỘNG (xếp theo luồng: chạm thẻ -> mở khóa -> khóa / hoàn tất)
// =====================================================================
static void hanhDongKhongLamGi (SuKien* suKien) {
    return;
}

// ---- Chạm thẻ ở màn chính ----
// [HÀNH ĐỘNG]
static void chonNganDangThaoTacTheoUIDTrongSuKien (SuKien* suKien) {
    memcpy(UIDDangThaoTac, suKien->giaTriTheUID, DO_DAI_UID);
    nganDangThaoTac = timNganLienKetVoiUID(suKien->giaTriTheUID);
}

static void chonNganDangThaoTacChoUIDMoi (SuKien* suKien) {
    memcpy(UIDDangThaoTac, suKien->giaTriTheUID, DO_DAI_UID);
    nganDangThaoTac = timNganTrong();
}

static void thongBaoTuDay (SuKien* suKien) {
    thongBao = TB_TU_DAY;
}

// ---- Mở khóa (vào màn CHỜ MỞ CỬA) ----
// [HÀNH ĐỘNG] Ghi nhớ lý do mở và mở khóa ngăn đang thao tác (đi vào màn CHỜ MỞ CỬA).
static void moKhoaNganDeGuiDo (SuKien* suKien) {
    lyDoMoNgan = LY_DO_GUI_DO;
    khoaNgan(nganDangThaoTac, false);
}

static void moKhoaNganDeMoTam (SuKien* suKien) {
    lyDoMoNgan = LY_DO_MO_TAM;
    khoaNgan(nganDangThaoTac, false);
}

static void moKhoaNganDeTraNgan (SuKien* suKien) {
    lyDoMoNgan = LY_DO_TRA_NGAN;
    khoaNgan(nganDangThaoTac, false);
}

static void moKhoaNganDeQuanTri (SuKien* suKien) {
    lyDoMoNgan = LY_DO_QUAN_TRI;
    khoaNgan(nganDangThaoTac, false);
}

// ---- Khóa lại ----
// [HÀNH ĐỘNG] Khóa ngăn đang thao tác, không đổi chủ ngăn.
// Dùng khi: Quay lại ở màn CHỜ MỞ CỬA; rời màn THÔNG BÁO khi cửa đã đóng đủ 3 s.
static void khoaNganDangThaoTac (SuKien* suKien) {
    khoaNgan(nganDangThaoTac, true);
}

// [HÀNH ĐỘNG] Hết giờ mà cửa chưa mở: khóa lại, báo hết giờ.
static void khoaNganVaThongBaoHetGio (SuKien* suKien) {
    khoaNgan(nganDangThaoTac, true);
    thongBao = TB_HET_GIO;
}

// ---- Hoàn tất khi cửa đóng (rời màn CỬA ĐANG MỞ) ----
// [HÀNH ĐỘNG] Cửa đã mở rồi đóng: cập nhật chủ ngăn theo lý do mở, chọn thông báo.
// CHƯA khóa: khóa khi rời màn THÔNG BÁO. Nơi DUY NHẤT đổi chủ ngăn theo thao tác người dùng.
static void hoanTatThaoTac (SuKien* suKien) {
    switch (lyDoMoNgan) {
        case LY_DO_GUI_DO:      // gán thẻ đang thao tác làm chủ ngăn
            memcpy(UIDCuaNgan[nganDangThaoTac], UIDDangThaoTac, DO_DAI_UID);
            thoiDiemLienKet[nganDangThaoTac] = time(NULL);
            thongBao = TB_DA_GUI;
            break;
        case LY_DO_MO_TAM:      // giữ nguyên chủ ngăn
            thongBao = TB_MO_TAM;
            break;
        case LY_DO_TRA_NGAN:    // xóa chủ ngăn = ghi UID toàn 0
            memset(UIDCuaNgan[nganDangThaoTac], 0, DO_DAI_UID);
            thongBao = TB_DA_TRA;
            break;
        case LY_DO_QUAN_TRI:    // giữ nguyên chủ ngăn
        case LY_DO_WEB:
            thongBao = TB_QUAN_TRI_DA_KHOA;
            break;
    }
}

// ---- Quản trị ----
// [HÀNH ĐỘNG] Vào màn NHẬP MÃ: 6 ô đặt sẵn 000000, chưa sửa ô nào.
static void batDauNhapMa (SuKien* suKien) {
    memset(maDangNhap, O_CHUA_NHAP, SO_O_MA);
    dangSuaO = false;
}

// [HÀNH ĐỘNG] Nhấn giữ ở một ô mã: bắt đầu sửa ô đó (thả nút là chốt, xem xuLySuKien).
static void batDauSuaO (SuKien* suKien) {
    uint8_t* oDangChon = &maDangNhap[nutDangChon - 1];
    if (*oDangChon == O_CHUA_NHAP) *oDangChon = 0;                  // ô chưa nhập: bắt đầu từ 0
    dangSuaO = true;
}

static void thongBaoSaiMa (SuKien* suKien) {
    thongBao = TB_SAI_MA;
}

// [HÀNH ĐỘNG] Từ màn QUẢN TRỊ vào CHỌN NGĂN: con trỏ đặt ở ô ngăn 1.
static void chonNganDauTien (SuKien* suKien) {
    nganDangThaoTac = 0;
}

// [HÀNH ĐỘNG] Màn CHỌN NGĂN: ngăn đang thao tác = ô ngăn đang chọn (con trỏ 1..3 -> ngăn 0..2).
static void chonNganTheoONganDangChon (SuKien* suKien) {
    nganDangThaoTac = nutDangChon - 1;
}

// [HÀNH ĐỘNG] Thu hồi: xóa chủ ngăn (ghi UID toàn 0), không mở cửa.
static void thuHoiNgan (SuKien* suKien) {
    memset(UIDCuaNgan[nganDangThaoTac], 0, DO_DAI_UID);
    thongBao = TB_DA_THU_HOI;
}

// ---- Mã quản trị mới (TOTP) ----
// [HÀNH ĐỘNG] Vào màn MÃ MỚI QR: sinh khóa mới (chỉ trong RAM) và chuỗi QR cho app xác thực.
static void taoMaMoi (SuKien* suKien) {
    taoSecretTOTP(secretMoi);
    taoChuoiQRTOTP(secretMoi, chuoiQRMaMoi, sizeof(chuoiQRMaMoi));
}

// [HÀNH ĐỘNG] Mã nhập khớp khóa mới -> lưu đè khóa cũ (app và tủ đã chắc chắn giống nhau).
static void luuMaMoi (SuKien* suKien) {
    memcpy(secretQuanTri, secretMoi, DO_DAI_SECRET);
    coSecretQuanTri = true;
    thongBao = TB_DA_LUU_MA;
    inLog("Da luu ma quan tri moi (TOTP)\n");
}

// ---- Mạng ----
// [HÀNH ĐỘNG] Vào màn WIFI QR: bật BLE cấp Wi-Fi, chưa có lỗi.
// Nhớ vào từ đâu (manHinh lúc này vẫn là màn cũ) để Quay lại / xong đi về đúng chỗ.
static void batDauCapWifiTuFSM (SuKien* suKien) {
    capWifiTuQuanTri = manHinh == MAN_CAU_HINH;
    trangThaiCap = CAP_CHO_DIEN_THOAI;
    batDauCapWifi();
}

// [HÀNH ĐỘNG] Rời màn WIFI QR (Quay lại / hết giờ) hoặc rời thông báo đã kết nối: tắt BLE.
// Chưa có IP thì taskCapWifi trả lại Wi-Fi cũ.
static void dungCapWifiTuFSM (SuKien* suKien) {
    dungCapWifi();
}

// [HÀNH ĐỘNG] Điện thoại đổi trạng thái (nối / ngắt / gửi Wi-Fi / lỗi): ghi lại để màn QR hiện.
// Vừa báo sai mật khẩu / không thấy mạng mà app ngắt BLE thì giữ lỗi đó (người dùng cần biết lý do).
static void ghiTrangThaiCap (SuKien* suKien) {
    bool dangLoi = trangThaiCap == CAP_SAI_MAT_KHAU || trangThaiCap == CAP_KHONG_THAY_MANG;
    if (dangLoi && suKien->trangThaiCap == CAP_DA_NGAT) return;
    trangThaiCap = suKien->trangThaiCap;
}

static void thongBaoDaKetNoiWifi (SuKien* suKien) {
    thongBao = TB_DA_KET_NOI_WIFI;
}

// ---- Web ----
static void batDauQuanTriWeb (SuKien* suKien) {
    dangQuanTriWeb = true;
    inLog("Web: quan tri dang nhap\n");
}

static void ketThucQuanTriWeb (SuKien* suKien) {
    dangQuanTriWeb = false;
    inLog("Web: quan tri dang xuat\n");
}

// [HÀNH ĐỘNG] Web mở ngăn: đi tiếp luồng CHỜ MỞ CỬA như quản trị trên tủ.
static void moKhoaNganChoWeb (SuKien* suKien) {
    nganDangThaoTac = suKien->soNgan - 1;
    lyDoMoNgan = LY_DO_WEB;
    khoaNgan(nganDangThaoTac, false);
}

// [HÀNH ĐỘNG] Web thu hồi: xóa chủ ngăn, ở lại màn WEB.
static void thuHoiNganTuWeb (SuKien* suKien) {
    nganDangThaoTac = suKien->soNgan - 1;
    memset(UIDCuaNgan[nganDangThaoTac], 0, DO_DAI_UID);
    inLog("Web: thu hoi ngan %d\n", nganDangThaoTac + 1);
}

// =====================================================================
// 8. BẢNG ĐIỀU HƯỚNG (xếp theo thứ tự màn, giống luong_giao_dien.txt)
// =====================================================================
typedef bool(* HamDieuKien) (SuKien* suKien);
typedef void(* HamHanhDong) (SuKien* suKien);
typedef struct {
    ManHinh     manHienTai;
    LoaiSuKien  loaiSuKien;
    HamDieuKien dieuKien;
    HamHanhDong hanhDong;
    ManHinh     manTiepTheo;
} DieuHuong;

static const DieuHuong bangDieuHuong [] = {
//  ---- 01 MÀN CHÍNH ----
    {MAN_CHINH,     SU_KIEN_THE,    laUIDDaLienKet,     chonNganDangThaoTacTheoUIDTrongSuKien,      MAN_THE_DA_DK},
    {MAN_CHINH,     SU_KIEN_THE,    conNganTrong,       chonNganDangThaoTacChoUIDMoi,               MAN_NGAN_MOI},
    {MAN_CHINH,     SU_KIEN_THE,    dieuKienLuonDung,   thongBaoTuDay,                              MAN_THONG_BAO},
    {MAN_CHINH,     SU_KIEN_NHAN,   laMangDu,           batDauNhapMa,                               MAN_NHAP_MA},   // nút duy nhất: Quản trị
    {MAN_CHINH,     SU_KIEN_NHAN,   dieuKienLuonDung,   batDauCapWifiTuFSM,                         MAN_WIFI_QR},   // mất Wi-Fi / mất giờ: cấp Wi-Fi
    {MAN_CHINH,     SU_KIEN_WEB_DANG_NHAP, dieuKienLuonDung, batDauQuanTriWeb,                      MAN_WEB},       // chỉ đăng nhập web được ở màn chính

//  ---- 02 NGĂN MỚI: [Quay lại] [Nhận ngăn] ----
    {MAN_NGAN_MOI,  SU_KIEN_NHAN,   dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_CHINH},
    {MAN_NGAN_MOI,  SU_KIEN_NHAN,   dangChonNutGiuaVaCoAdapter, moKhoaNganDeGuiDo,                          MAN_CHO_MO_CUA},
    {MAN_NGAN_MOI,  SU_KIEN_HET_GIO,dieuKienLuonDung,   hanhDongKhongLamGi,                         MAN_CHINH},

//  ---- 03 CHỜ MỞ CỬA: [Quay lại] ----
    {MAN_CHO_MO_CUA,SU_KIEN_NGAN,   laCuaNganDangThaoTacMo,     hanhDongKhongLamGi,                 MAN_CUA_DANG_MO},
    {MAN_CHO_MO_CUA,SU_KIEN_NHAN,   laWebMoNganVaChonNutTrai,   khoaNganDangThaoTac,                MAN_WEB},
    {MAN_CHO_MO_CUA,SU_KIEN_WEB_QUAY_LAI, laWebMoNgan,          khoaNganDangThaoTac,                MAN_WEB},       // Quay lại trên web
    {MAN_CHO_MO_CUA,SU_KIEN_NHAN,   laQuanTriMoNganVaChonNutTrai, khoaNganDangThaoTac,              MAN_QUAN_TRI},
    {MAN_CHO_MO_CUA,SU_KIEN_NHAN,   dangChonNutTrai,    khoaNganDangThaoTac,                        MAN_CHINH},
    {MAN_CHO_MO_CUA,SU_KIEN_HET_GIO,dieuKienLuonDung,   khoaNganVaThongBaoHetGio,                   MAN_THONG_BAO},

//  ---- 04 CỬA ĐANG MỞ: cửa đóng là sang THÔNG BÁO ngay (chưa khóa) ----
    {MAN_CUA_DANG_MO,SU_KIEN_NGAN,  laCuaNganDangThaoTacDong,   hoanTatThaoTac,                     MAN_THONG_BAO},

//  ---- 05 THÔNG BÁO: hết 3 s mà cửa đang đóng thì khóa rồi rời màn (cửa mở -> chờ đóng lại đủ 3 s) ----
    {MAN_THONG_BAO,SU_KIEN_HET_GIO, laThongBaoMaMoi,                hanhDongKhongLamGi,             MAN_CAU_HINH},  // đã lưu mã mới: không đụng ngăn
    {MAN_THONG_BAO,SU_KIEN_HET_GIO, laThongBaoMangTuQuanTri,        dungCapWifiTuFSM,               MAN_CAU_HINH},  // cấp Wi-Fi xong: tắt BLE, không đụng ngăn
    {MAN_THONG_BAO,SU_KIEN_HET_GIO, laThongBaoMang,                 dungCapWifiTuFSM,               MAN_CHINH},
    {MAN_THONG_BAO,SU_KIEN_HET_GIO, laThongBaoCuaWebVaCuaDong,      khoaNganDangThaoTac,            MAN_WEB},
    {MAN_THONG_BAO,SU_KIEN_HET_GIO, laThongBaoCuaQuanTriVaCuaDong,  khoaNganDangThaoTac,            MAN_QUAN_TRI},
    {MAN_THONG_BAO,SU_KIEN_HET_GIO, cuaNganDangThaoTacDangDong,     khoaNganDangThaoTac,            MAN_CHINH},

//  ---- 06 THẺ ĐÃ ĐĂNG KÝ: [Quay lại] [Mở tạm] [Trả ngăn] ----
    {MAN_THE_DA_DK, SU_KIEN_NHAN,   dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_CHINH},
    {MAN_THE_DA_DK, SU_KIEN_NHAN,   dangChonNutGiuaVaCoAdapter, moKhoaNganDeMoTam,                          MAN_CHO_MO_CUA},
    {MAN_THE_DA_DK, SU_KIEN_NHAN,   dangChonNutPhaiVaCoAdapter, moKhoaNganDeTraNgan,                        MAN_CHO_MO_CUA},
    {MAN_THE_DA_DK,SU_KIEN_HET_GIO, dieuKienLuonDung,   hanhDongKhongLamGi,                         MAN_CHINH},

//  ---- 07 NHẬP MÃ: [Quay lại] [ô1..ô6] [Xác nhận] ----
    {MAN_NHAP_MA,   SU_KIEN_NHAN,   dangChonNutTrai,            hanhDongKhongLamGi,                 MAN_CHINH},
    {MAN_NHAP_MA,   SU_KIEN_NHAN,   dangChonXacNhanVaMaDung,    hanhDongKhongLamGi,                 MAN_QUAN_TRI},
    {MAN_NHAP_MA,   SU_KIEN_NHAN,   dangChonXacNhanVaDaNhapDu,  thongBaoSaiMa,                      MAN_THONG_BAO},   // chưa đủ 6 ô: không lệnh nào khớp -> bỏ qua
    {MAN_NHAP_MA,   SU_KIEN_NHAN,   dangChonOMa,                batDauSuaO,                         MAN_NHAP_MA},   // ở lại màn
    {MAN_NHAP_MA,   SU_KIEN_HET_GIO,dieuKienLuonDung,           hanhDongKhongLamGi,                 MAN_CHINH},

//  ---- 08 QUẢN TRỊ: [Quay lại] [Quản lý ngăn] [Cấu hình] ----
    {MAN_QUAN_TRI,  SU_KIEN_NHAN,   dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_CHINH},
    {MAN_QUAN_TRI,  SU_KIEN_NHAN,   dangChonNutGiua,    chonNganDauTien,                            MAN_CHON_NGAN},
    {MAN_QUAN_TRI,  SU_KIEN_NHAN,   dangChonNutPhai,    hanhDongKhongLamGi,                         MAN_CAU_HINH},
    {MAN_QUAN_TRI,  SU_KIEN_HET_GIO,dieuKienLuonDung,   hanhDongKhongLamGi,                         MAN_CHINH},

//  ---- 09 CHỌN NGĂN: [Quay lại] [ô ngăn 1] [ô ngăn 2] [ô ngăn 3] ----
    {MAN_CHON_NGAN, SU_KIEN_NHAN,   dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_QUAN_TRI},
    {MAN_CHON_NGAN, SU_KIEN_NHAN,   dangChonONgan,      chonNganTheoONganDangChon,                  MAN_QUAN_LY_NGAN},
    {MAN_CHON_NGAN, SU_KIEN_HET_GIO,dieuKienLuonDung,   hanhDongKhongLamGi,                         MAN_QUAN_TRI},

//  ---- 10 QUẢN LÝ NGĂN: [Quay lại] [Mở ngăn] [Thu hồi] ----
    {MAN_QUAN_LY_NGAN,SU_KIEN_NHAN, dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_CHON_NGAN},
    {MAN_QUAN_LY_NGAN,SU_KIEN_NHAN, dangChonNutGiuaVaCoAdapter, moKhoaNganDeQuanTri,                        MAN_CHO_MO_CUA},
    {MAN_QUAN_LY_NGAN,SU_KIEN_NHAN, dangChonNutPhai,    thuHoiNgan,                                 MAN_THONG_BAO},
    {MAN_QUAN_LY_NGAN,SU_KIEN_HET_GIO,dieuKienLuonDung, hanhDongKhongLamGi,                         MAN_QUAN_TRI},

//  ---- 11 WIFI QR: [Quay lại], điện thoại quét QR để cấp Wi-Fi qua BLE ----
    {MAN_WIFI_QR,   SU_KIEN_NHAN,   laCapWifiTuQuanTriVaChonNutTrai, dungCapWifiTuFSM,              MAN_CAU_HINH},
    {MAN_WIFI_QR,   SU_KIEN_NHAN,   dangChonNutTrai,    dungCapWifiTuFSM,                           MAN_CHINH},
    {MAN_WIFI_QR,   SU_KIEN_CAP_WIFI_TRANG_THAI,        dieuKienLuonDung, ghiTrangThaiCap,          MAN_WIFI_QR},   // ở lại, hiện trạng thái, đếm lại 180 s
    {MAN_WIFI_QR,   SU_KIEN_CAP_WIFI_XONG,              dieuKienLuonDung, thongBaoDaKetNoiWifi,     MAN_THONG_BAO},      // app đã đọc kết quả, BLE tắt khi rời thông báo
    {MAN_WIFI_QR,   SU_KIEN_HET_GIO,dieuKienLuonDung,   dungCapWifiTuFSM,                           MAN_CHINH},


//  ---- 12 MÃ MỚI QR: [Quay lại] [Tiếp tục], app xác thực quét QR ----
    {MAN_MA_MOI_QR, SU_KIEN_NHAN,   dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_CAU_HINH},
    {MAN_MA_MOI_QR, SU_KIEN_NHAN,   dangChonNutGiua,    batDauNhapMa,                               MAN_MA_MOI_NHAP},
    {MAN_MA_MOI_QR, SU_KIEN_HET_GIO,dieuKienLuonDung,   hanhDongKhongLamGi,                         MAN_QUAN_TRI},

//  ---- 13 XÁC NHẬN MÃ MỚI: [Quay lại] [ô1..ô6] [Xác nhận], nhập mã app đang hiện ----
    {MAN_MA_MOI_NHAP,SU_KIEN_NHAN,  dangChonNutTrai,            hanhDongKhongLamGi,                 MAN_MA_MOI_QR},
    {MAN_MA_MOI_NHAP,SU_KIEN_NHAN,  dangChonXacNhanVaMaMoiDung, luuMaMoi,                           MAN_THONG_BAO},
    {MAN_MA_MOI_NHAP,SU_KIEN_NHAN,  dangChonXacNhanVaDaNhapDu,  batDauNhapMa,                       MAN_MA_MOI_NHAP},   // sai: xóa 6 ô, nhập lại
    {MAN_MA_MOI_NHAP,SU_KIEN_NHAN,  dangChonOMa,                batDauSuaO,                         MAN_MA_MOI_NHAP},
    {MAN_MA_MOI_NHAP,SU_KIEN_HET_GIO,dieuKienLuonDung,          hanhDongKhongLamGi,                 MAN_QUAN_TRI},

//  ---- 14 WEB: quản trị dùng web, tủ không nhận thao tác; 30 s không có lệnh thì tự đăng xuất ----
    {MAN_WEB,       SU_KIEN_WEB_MO_NGAN,   coAdapter,        moKhoaNganChoWeb,                      MAN_CHO_MO_CUA},
    {MAN_WEB,       SU_KIEN_WEB_THU_HOI,   dieuKienLuonDung, thuHoiNganTuWeb,                       MAN_WEB},       // ở lại, đếm lại 30 s
    {MAN_WEB,       SU_KIEN_WEB_QUAY_LAI,  dieuKienLuonDung, ketThucQuanTriWeb,                     MAN_CHINH},     // đăng xuất
    {MAN_WEB,       SU_KIEN_HET_GIO,       dieuKienLuonDung, ketThucQuanTriWeb,                     MAN_CHINH},

//  ---- 15 CẤU HÌNH: [Quay lại] [Mã PIN mới] [Wi-Fi mới] ----
    {MAN_CAU_HINH,  SU_KIEN_NHAN,   dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_QUAN_TRI},
    {MAN_CAU_HINH,  SU_KIEN_NHAN,   dangChonNutGiua,    taoMaMoi,                                   MAN_MA_MOI_QR},
    {MAN_CAU_HINH,  SU_KIEN_NHAN,   dangChonNutPhai,    batDauCapWifiTuFSM,                         MAN_WIFI_QR},
    {MAN_CAU_HINH,  SU_KIEN_HET_GIO,dieuKienLuonDung,   hanhDongKhongLamGi,                         MAN_QUAN_TRI},
};
#define SO_LENH_DIEU_HUONG (sizeof(bangDieuHuong)/sizeof(bangDieuHuong[0]))

// =====================================================================
// 9. BỘ MÁY
// =====================================================================
// Nơi DUY NHẤT đổi màn: gán màn mới và in log.
// Chuyển sang CHÍNH màn đang đứng = ở lại màn đó, giữ nguyên con trỏ.
static void chuyenMan (ManHinh manMoi) {
    thoiDiemVaoMan = xTaskGetTickCount();
    if (manMoi != manHinh) {
        // vào CHỌN NGĂN: con trỏ ở ô của ngăn đang thao tác; các màn khác: con trỏ về 0
        nutDangChon = (manMoi == MAN_CHON_NGAN) ? nganDangThaoTac + 1 : 0;
    }
    manHinh = manMoi;
    datQuetThe(manMoi == MAN_CHINH);                                // chỉ màn chính dùng thẻ
    inLog("Chuyen sang man %02d (ngan %d, ly do %d, thong bao %d)\n", manMoi, nganDangThaoTac + 1, lyDoMoNgan, thongBao);
}

static void xuLySuKien (SuKien* suKien) {
    if (suKien->loaiSuKien == SU_KIEN_XOAY) {
        const uint8_t soNutCuaManHinh = soNutCuaMan[manHinh];
        if ((manHinh == MAN_NHAP_MA || manHinh == MAN_MA_MOI_NHAP) && dangSuaO) {                   // đang sửa ô: xoay đổi số 0..9
            uint8_t* oDangSua = &maDangNhap[nutDangChon - 1];
            *oDangSua = (*oDangSua + suKien->giaTriXoay + 10) % 10;
            inLog("Sua o ma %d\n", nutDangChon);                    // không in số: ai vào trang /log cũng đọc được
        } else if (soNutCuaManHinh > 0) {
            nutDangChon = (nutDangChon + suKien->giaTriXoay + soNutCuaManHinh) % soNutCuaManHinh;
            inLog("Con tro %d\n", nutDangChon);
        }
        thoiDiemVaoMan = xTaskGetTickCount();
        return;                                                     // XOAY dừng ở đây
    }
    if (suKien->loaiSuKien == SU_KIEN_NHAN && suKien->giaTriNhan != 0) {     // thả nút: không tra bảng
        if (dangSuaO) {                                             // đang sửa ô mã: thả là chốt số
            dangSuaO = false;
            thoiDiemVaoMan = xTaskGetTickCount();
        }
        return;
    }
    if (suKien->loaiSuKien == SU_KIEN_NGAN) {                       // không return: màn 03 vẫn cần tra bảng
        nganDangMo[suKien->soNgan - 1] = (suKien->giaTriDongMo == MUC_CUA_MO);
        if (!nganDangMo[suKien->soNgan - 1]) thoiDiemDongCua[suKien->soNgan - 1] = xTaskGetTickCount();
        thoiDiemVaoMan = xTaskGetTickCount();                       // có thao tác cửa: đếm lại
    }
    if (suKien->loaiSuKien == SU_KIEN_NGUON_ADAPTER) {              // bảng không có lệnh cho sự kiện này
        coNguonAdapter = suKien->coNguonAdapter;
        thoiDiemVaoMan = xTaskGetTickCount();                       // đếm giờ đi ngủ từ lúc này
        inLog("Nguon adapter: %s\n", coNguonAdapter ? "CO" : "MAT (chay pin)");
        return;
    }

    // Mọi sự kiện còn lại (THẺ, NHAN xuống, HẾT GIỜ, NGĂN) đều tra bảng
    for (int i = 0; i < SO_LENH_DIEU_HUONG; i++) {
        const DieuHuong* dieuHuong = &bangDieuHuong[i];
        if (dieuHuong->manHienTai == manHinh && dieuHuong->loaiSuKien == suKien->loaiSuKien && dieuHuong->dieuKien(suKien)) {
            dieuHuong->hanhDong(suKien);
            chuyenMan(dieuHuong->manTiepTheo);
            return;
        }
    }
}

// Hết thời gian chờ của màn hiện tại -> tạo sự kiện HẾT GIỜ, xử lý như sự kiện thường
static void kiemTraThoiGian () {
    uint32_t thoiGianCho = thoiGianChoCuaMan[manHinh];
    if (thoiGianCho == 0) return;                                   // màn không hết giờ
    if (xTaskGetTickCount() - thoiDiemVaoMan >= pdMS_TO_TICKS(thoiGianCho)) {
        SuKien suKienHetGio = { .loaiSuKien = SU_KIEN_HET_GIO };
        xuLySuKien(&suKienHetGio);
    }
}

// =====================================================================
// 10. GỬI TRẠNG THÁI SANG ESP PHỤ
// =====================================================================
// Cuối mỗi vòng taskFSM: điền trạng thái hiển thị từ dữ liệu FSM (không sửa biến nào), rồi
//   - trạng thái KHÁC lần gửi trước -> gửi ngay (xoay encoder hiện liền trên màn);
//   - không đổi -> đủ CHU_KY_GUI_MS mới gửi lại (nhịp tim: ESP phụ biết liên kết còn sống).
#define CHU_KY_GUI_MS   250
static void guiTrangThaiChoEspPhu () {
    static TrangThaiHeThong daGui;                  // gói gửi lần trước
    static TickType_t thoiDiemGuiCuoi;

    TrangThaiHeThong trangThai = {
        .manHinh         = manHinh,
        .thongBao        = thongBao,
        .nganDangThaoTac = nganDangThaoTac,
        .nutDangChon     = nutDangChon,
        .coNguonAdapter  = coNguonAdapter,
        .dangSuaO        = dangSuaO,
        .trangThaiMang   = layTrangThaiMang(),
        .gio             = 0xFF,
        .trangThaiCap    = trangThaiCap,
    };
    uint32_t ip = layIP();
    memcpy(trangThai.ip, &ip, 4);
    memcpy(trangThai.maDangNhap, maDangNhap, SO_O_MA);

    // N = số giây còn lại của màn, làm tròn lên (0 nếu màn không đếm hoặc đã hết)
    uint32_t thoiGianCho = thoiGianChoCuaMan[manHinh];
    uint32_t daQua = pdTICKS_TO_MS(xTaskGetTickCount() - thoiDiemVaoMan);
    if (thoiGianCho > daQua) trangThai.soGiayConLai = (thoiGianCho - daQua + 999) / 1000;

    time_t bayGio = time(NULL);
    if (bayGio > 1700000000) {                      // đồng hồ đã được SNTP chỉnh (sau năm 2023); RTC giữ giờ qua deep sleep
        struct tm gio;
        localtime_r(&bayGio, &gio);
        trangThai.gio = gio.tm_hour;
        trangThai.phut = gio.tm_min;
        trangThai.ngay = gio.tm_mday;
        trangThai.thang = gio.tm_mon + 1;           // tm_mon: 0..11
        trangThai.nam = gio.tm_year - 100;          // tm_year: số năm từ 1900
    }

    for (uint8_t i = 0; i < SO_NGAN; i++) {
        trangThai.nganDaLienKet[i] = memcmp(UIDCuaNgan[i], UIDCuaNganTrong, DO_DAI_UID) != 0;
        trangThai.nganDangMo[i] = nganDangMo[i];
        trangThai.nganDangKhoa[i] = nganDangKhoa[i];
    }

    bool daDoi  = memcmp(&trangThai, &daGui, sizeof(TrangThaiHeThong)) != 0;
    bool denHan = xTaskGetTickCount() - thoiDiemGuiCuoi >= pdMS_TO_TICKS(CHU_KY_GUI_MS);
    if (!daDoi && !denHan) return;

    // Gửi QR trước trạng thái để ESP phụ không vẽ QR cũ khi vừa chuyển màn
    if (manHinh == MAN_WIFI_QR)   guiQR(layChuoiQR());
    if (manHinh == MAN_MA_MOI_QR) guiQR(chuoiQRMaMoi);
    guiTrangThai(trangThai);
    daGui = trangThai;
    thoiDiemGuiCuoi = xTaskGetTickCount();
}

// =====================================================================
// 11. NGỦ
// =====================================================================
// Đưa PN532 vào PowerDown, đặt nguồn đánh thức rồi deep sleep. Không trả về:
// thức dậy là chạy lại app_main từ đầu (UIDCuaNgan còn nguyên nhờ RTC_DATA_ATTR).
static void diNgu () {
    inLog("Di ngu: chay pin va %d s khong co tac dong\n", THOI_GIAN_CHO_NGU / 1000);
    nguPN532();
    nguCongTac();                           // công tắc không tốn điện lúc ngủ
    nguUart();                              // giữ TX mức cao
    gpio_deep_sleep_hold_en();              // giữ trạng thái chân lúc ngủ
    // IO0 = SW encoder (nhấn: mức thấp), IO1 = DT encoder (xoay: xuống thấp), IO4 = có adapter lại (mức cao)
    esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown((1ULL << GPIO_NUM_0) | (1ULL << GPIO_NUM_1), ESP_GPIO_WAKEUP_GPIO_LOW);
    esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown(1ULL << GPIO_NUM_4, ESP_GPIO_WAKEUP_GPIO_HIGH);
    esp_deep_sleep_start();
}

// Chạy pin, đang ở MÀN CHÍNH và đứng yên đủ THOI_GIAN_CHO_NGU -> ngủ.
// Màn khác đều tự hết giờ về MÀN CHÍNH, nên không bao giờ ngủ giữa chừng một thao tác.
// thoiDiemVaoMan được đặt lại khi vào màn, khi xoay, khi đóng mở cửa.
static void kiemTraDiNgu () {
    if (manHinh != MAN_CHINH || coNguonAdapter) return;
    if (xTaskGetTickCount() - thoiDiemVaoMan >= pdMS_TO_TICKS(THOI_GIAN_CHO_NGU)) {
        diNgu();
    }
}

// =====================================================================
// 12. KHÓA NGĂN MỞ LÚC KHỞI ĐỘNG
// =====================================================================
// Ngăn có cửa mở lúc khởi động thì để Unlock; khi cửa đóng yên đủ THOI_GIAN_KHOA_SAU_DONG
// thì tự khóa (không đổi màn). Cửa mở lại trong lúc chờ -> chờ lần đóng sau.
static void kiemTraKhoaSauKhoiDong () {
    for (uint8_t i = 0; i < SO_NGAN; i++) {
        if (canKhoaSauKhoiDong[i] && !nganDangMo[i] &&
            xTaskGetTickCount() - thoiDiemDongCua[i] >= pdMS_TO_TICKS(THOI_GIAN_KHOA_SAU_DONG)) {
            inLog("Ngan %d mo luc khoi dong, da dong du %d s -> khoa\n", i + 1, THOI_GIAN_KHOA_SAU_DONG / 1000);
            khoaNgan(i, true);                      // khoaNgan() xóa luôn canKhoaSauKhoiDong[i]
        }
    }
}

// =====================================================================
// 13. TASK VÀ KHỞI TẠO
// =====================================================================
// Task FSM: vào màn chính, rồi lặp lại việc chờ sự kiện từ hàng đợi (tối đa 100 ms) và xử lý.
static void taskFSM (void*) {
    SuKien suKien;
    chuyenMan(MAN_CHINH);
    while (1) {
        if (xQueueReceive(hangDoiSuKien, &suKien, pdMS_TO_TICKS(100)) == pdTRUE) {
            xuLySuKien(&suKien);
        }
        kiemTraThoiGian();
        kiemTraKhoaSauKhoiDong();
        kiemTraDiNgu();
        guiTrangThaiChoEspPhu();
    }
}

// Nhận trạng thái đầu vào đọc NGAY lúc khởi động / thức dậy, rồi tạo task FSM (ưu tiên 5).
// mucCongTacBanDau: mức thô của 3 công tắc; coNguonAdapterBanDau: có adapter hay không.
void khoiTaoFSM (QueueHandle_t hangDoi, const bool mucCongTacBanDau[SO_NGAN], bool coNguonAdapterBanDau) {
    hangDoiSuKien = hangDoi;
    coNguonAdapter = coNguonAdapterBanDau;
    inLog("Khoi dong: nguon adapter %s\n", coNguonAdapter ? "CO" : "MAT (chay pin)");
    for (uint8_t i = 0; i < SO_NGAN; i++) {
        nganDangMo[i] = (mucCongTacBanDau[i] == MUC_CUA_MO);
        nganDangKhoa[i] = !nganDangMo[i];                           // cửa đang mở thì để Unlock
        canKhoaSauKhoiDong[i] = nganDangMo[i];                      // ... và tự khóa khi đóng yên đủ 3 s
        inLog("Khoi dong: cua ngan %d %s -> servo %s\n", i + 1, nganDangMo[i] ? "MO" : "DONG",
               nganDangKhoa[i] ? "KHOA" : "MO KHOA");
    }
    xTaskCreate(taskFSM, "taskFSM", 4096, NULL, 5, NULL);
}

// =====================================================================
// 14. CHO WEB ĐỌC (chạy trong task web, chỉ đọc)
// =====================================================================
bool kiemTraMaQuanTri (const uint8_t ma[SO_O_MA]) {
    if (coSecretQuanTri) return kiemTraTOTP(secretQuanTri, ma);
    return memcmp(ma, MA_QUAN_TRI, SO_O_MA) == 0;
}

void layThongTinWeb (ThongTinWeb* thongTin) {
    thongTin->dangRanh = manHinh == MAN_CHINH;
    thongTin->dangQuanTriWeb = dangQuanTriWeb;
    thongTin->manHinh = manHinh;
    thongTin->nganDangThaoTac = nganDangThaoTac;
    uint32_t thoiGianCho = thoiGianChoCuaMan[manHinh];
    uint32_t daQua = pdTICKS_TO_MS(xTaskGetTickCount() - thoiDiemVaoMan);
    thongTin->soGiayConLai = thoiGianCho > daQua ? (thoiGianCho - daQua + 999) / 1000 : 0;
    thongTin->coNguonAdapter = coNguonAdapter;
    memcpy(thongTin->UID, UIDCuaNgan, sizeof(UIDCuaNgan));
    memcpy(thongTin->thoiDiemLienKet, thoiDiemLienKet, sizeof(thoiDiemLienKet));
    memcpy(thongTin->nganDangMo, nganDangMo, sizeof(nganDangMo));
    memcpy(thongTin->nganDangKhoa, nganDangKhoa, sizeof(nganDangKhoa));
}
