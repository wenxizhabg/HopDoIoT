#include "fsm/fsm.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "portmacro.h"
#include "su_kien.h"
#include "states_transfer.h"
#include "pn532/pn532.h"
#include "mang/mang.h"
#include "esp_attr.h"
#include "esp_sleep.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

// =====================================================================
// 1. HẰNG SỐ
// =====================================================================
#define SO_NGAN     3
#define SO_MAN_HINH 12
#define MUC_CUA_MO  0       // mức công tắc khi cửa MỞ: đóng = 1, mở = 0
#define THOI_GIAN_CHO_NGU   30000   // ms: thời gian timeout để chuyển vào deep sleep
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
    MAN_WIFI_QR,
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
} ThongBao;

// Lý do ngăn được mở khóa (vào màn CHỜ MỞ CỬA)
typedef enum {
    LY_DO_GUI_DO,   // Gửi đồ
    LY_DO_MO_TAM,   // Mở tạm
    LY_DO_TRA_NGAN, // Trả ngăn
    LY_DO_QUAN_TRI, // Quản trị mở ngăn
} LyDoMoNgan;

// =====================================================================
// 3. THUỘC TÍNH CỦA TỪNG MÀN (chỉ số = màn, màn không ghi = 0)
// =====================================================================
static const uint8_t soNutCuaMan [SO_MAN_HINH] = {
    [MAN_CHINH] = 1, [MAN_NGAN_MOI] = 2, [MAN_CHO_MO_CUA] = 1, [MAN_THE_DA_DK] = 3,
    [MAN_NHAP_MA] = 8,          // [Quay lại] [ô1..ô6] [Xác nhận]
    [MAN_QUAN_TRI] = 3, [MAN_CHON_NGAN] = 4, [MAN_QUAN_LY_NGAN] = 3,     // CHỌN NGĂN: [Quay lại] [ô ngăn 1..3]
    [MAN_WIFI_QR] = 1,          // [Quay lại]
};

static const uint32_t thoiGianChoCuaMan [SO_MAN_HINH] = {
    [MAN_NGAN_MOI] = 15000, [MAN_CHO_MO_CUA] = 10000,
    [MAN_THONG_BAO] = 3000, [MAN_THE_DA_DK] = 10000,
    [MAN_NHAP_MA] = 30000,  [MAN_QUAN_TRI] = 30000,     [MAN_CHON_NGAN] = 30000,   [MAN_QUAN_LY_NGAN] = 30000,
    [MAN_WIFI_QR] = 180000,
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
static uint8_t UIDDangThaoTac [DO_DAI_UID] = {};            // UID của thẻ đang thao tác (4 byte)
static int8_t nganDangThaoTac;                     // Biến lưu trạng thái đang thao tác với ngăn nào
static LyDoMoNgan lyDoMoNgan;
static ThongBao thongBao;

// Cửa
static bool nganDangMo [SO_NGAN];                  // ĐẦU VÀO: cửa Open/Close thực tế, cập nhật từ mọi sự kiện NGAN

// Nguồn và ngủ
static bool coNguonAdapter;                        // true = có adapter, false = đang chạy pin
static TickType_t thoiDiemSuKienMoiNhatXuatHien;             // lúc nhận sự kiện mới nhất từ hàng đợi

// Quản trị
static const uint8_t MA_QUAN_TRI [SO_O_MA] = {0, 0, 0, 0, 0, 0};   // mã quản trị mặc định
static uint8_t maDangNhap [SO_O_MA];               // 6 số đang nhập ở màn NHẬP MÃ
static bool dangSuaO;                              // màn NHẬP MÃ: true = xoay đổi số của ô đang chọn

// Mạng
static uint8_t loiCapWifi;                         // màn WIFI QR: lý do lỗi lần cấp gần nhất (LOI_WIFI_...)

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
    printf("Servo ngan %d: %s\n", ngan + 1, khoa ? "KHOA" : "MO KHOA");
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

// ---- Quản trị ----
// [ĐIỀU KIỆN] Màn NHẬP MÃ: con trỏ ở Xác nhận và 6 số đang nhập đúng mã quản trị.
static bool dangChonXacNhanVaMaDung (SuKien* suKien) {
    return nutDangChon == VI_TRI_XAC_NHAN && memcmp(maDangNhap, MA_QUAN_TRI, SO_O_MA) == 0;
}

// [ĐIỀU KIỆN] Màn NHẬP MÃ: con trỏ ở Xác nhận và đã nhập đủ 6 ô (đặt sau lệnh mã đúng -> nghĩa là mã sai).
static bool dangChonXacNhanVaDaNhapDu (SuKien* suKien) {
    return nutDangChon == VI_TRI_XAC_NHAN && memchr(maDangNhap, O_CHUA_NHAP, SO_O_MA) == NULL;
}

// [ĐIỀU KIỆN] Màn NHẬP MÃ: con trỏ ở một trong 6 ô mã.
static bool dangChonOMa (SuKien* suKien) {
    return nutDangChon >= 1 && nutDangChon <= SO_O_MA;
}

// [ĐIỀU KIỆN] Màn CHỌN NGĂN: con trỏ ở một trong 3 ô ngăn.
static bool dangChonONgan (SuKien* suKien) {
    return nutDangChon >= 1 && nutDangChon <= SO_NGAN;
}

// [ĐIỀU KIỆN] Thông báo đang hiện là kết quả thao tác của quản trị (để quay về màn QUẢN TRỊ).
static bool laThongBaoCuaQuanTri (SuKien* suKien) {
    return thongBao == TB_QUAN_TRI_DA_KHOA || thongBao == TB_DA_THU_HOI;
}

// [ĐIỀU KIỆN] Thông báo của quản trị và cửa ngăn đang thao tác đang đóng (khóa rồi về QUẢN TRỊ).
static bool laThongBaoCuaQuanTriVaCuaDong (SuKien* suKien) {
    return laThongBaoCuaQuanTri(suKien) && cuaNganDangThaoTacDangDong(suKien);
}

// ---- Mạng ----
// [ĐIỀU KIỆN] Có Wi-Fi và giờ SNTP còn mới -> Quản trị đi nhập mã; không thì đi cấp Wi-Fi.
static bool laMangDu (SuKien* suKien) {
    return layTrangThaiMang() == MANG_DU;
}

// [ĐIỀU KIỆN] Thông báo đang hiện là kết quả cấp Wi-Fi (không dính tới ngăn nào).
static bool laThongBaoMang (SuKien* suKien) {
    return thongBao == TB_DA_KET_NOI_WIFI;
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

// [HÀNH ĐỘNG] Nhấn ở một ô mã: vào / thoát chế độ sửa ô đó.
static void batTatSuaO (SuKien* suKien) {
    uint8_t* oDangChon = &maDangNhap[nutDangChon - 1];
    if (!dangSuaO && *oDangChon == O_CHUA_NHAP) *oDangChon = 0;     // bắt đầu sửa ô chưa nhập: cho bắt đầu từ 0
    dangSuaO = !dangSuaO;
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

// ---- Mạng ----
// [HÀNH ĐỘNG] Vào màn WIFI QR: bật BLE cấp Wi-Fi, chưa có lỗi.
static void batDauCapWifiTuFSM (SuKien* suKien) {
    loiCapWifi = LOI_WIFI_KHONG;
    batDauCapWifi();
}

// [HÀNH ĐỘNG] Rời màn WIFI QR khi chưa cấp xong (Quay lại / hết giờ): tắt BLE, Wi-Fi cũ giữ nguyên.
static void dungCapWifiTuFSM (SuKien* suKien) {
    dungCapWifi();
}

// [HÀNH ĐỘNG] Wi-Fi điện thoại gửi không vào được: ghi lý do để màn QR hiện, chờ gửi lại.
static void ghiLoiCapWifi (SuKien* suKien) {
    loiCapWifi = suKien->loiCapWifi;
}

static void thongBaoDaKetNoiWifi (SuKien* suKien) {
    thongBao = TB_DA_KET_NOI_WIFI;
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

//  ---- 02 NGĂN MỚI: [Quay lại] [Nhận ngăn] ----
    {MAN_NGAN_MOI,  SU_KIEN_NHAN,   dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_CHINH},
    {MAN_NGAN_MOI,  SU_KIEN_NHAN,   dangChonNutGiua,    moKhoaNganDeGuiDo,                          MAN_CHO_MO_CUA},
    {MAN_NGAN_MOI,  SU_KIEN_HET_GIO,dieuKienLuonDung,   hanhDongKhongLamGi,                         MAN_CHINH},

//  ---- 03 CHỜ MỞ CỬA: [Quay lại] ----
    {MAN_CHO_MO_CUA,SU_KIEN_NGAN,   laCuaNganDangThaoTacMo,     hanhDongKhongLamGi,                 MAN_CUA_DANG_MO},
    {MAN_CHO_MO_CUA,SU_KIEN_NHAN,   dangChonNutTrai,    khoaNganDangThaoTac,                        MAN_CHINH},
    {MAN_CHO_MO_CUA,SU_KIEN_HET_GIO,dieuKienLuonDung,   khoaNganVaThongBaoHetGio,                   MAN_THONG_BAO},

//  ---- 04 CỬA ĐANG MỞ: cửa đóng là sang THÔNG BÁO ngay (chưa khóa) ----
    {MAN_CUA_DANG_MO,SU_KIEN_NGAN,  laCuaNganDangThaoTacDong,   hoanTatThaoTac,                     MAN_THONG_BAO},

//  ---- 05 THÔNG BÁO: hết 3 s mà cửa đang đóng thì khóa rồi rời màn (cửa mở -> chờ đóng lại đủ 3 s) ----
    {MAN_THONG_BAO,SU_KIEN_HET_GIO, laThongBaoMang,                 hanhDongKhongLamGi,             MAN_CHINH},     // thông báo mạng: không đụng ngăn
    {MAN_THONG_BAO,SU_KIEN_HET_GIO, laThongBaoCuaQuanTriVaCuaDong,  khoaNganDangThaoTac,            MAN_QUAN_TRI},
    {MAN_THONG_BAO,SU_KIEN_HET_GIO, cuaNganDangThaoTacDangDong,     khoaNganDangThaoTac,            MAN_CHINH},

//  ---- 06 THẺ ĐÃ ĐĂNG KÝ: [Quay lại] [Mở tạm] [Trả ngăn] ----
    {MAN_THE_DA_DK, SU_KIEN_NHAN,   dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_CHINH},
    {MAN_THE_DA_DK, SU_KIEN_NHAN,   dangChonNutGiua,    moKhoaNganDeMoTam,                          MAN_CHO_MO_CUA},
    {MAN_THE_DA_DK, SU_KIEN_NHAN,   dangChonNutPhai,    moKhoaNganDeTraNgan,                        MAN_CHO_MO_CUA},
    {MAN_THE_DA_DK,SU_KIEN_HET_GIO, dieuKienLuonDung,   hanhDongKhongLamGi,                         MAN_CHINH},

//  ---- 07 NHẬP MÃ: [Quay lại] [ô1..ô6] [Xác nhận] ----
    {MAN_NHAP_MA,   SU_KIEN_NHAN,   dangChonNutTrai,            hanhDongKhongLamGi,                 MAN_CHINH},
    {MAN_NHAP_MA,   SU_KIEN_NHAN,   dangChonXacNhanVaMaDung,    hanhDongKhongLamGi,                 MAN_QUAN_TRI},
    {MAN_NHAP_MA,   SU_KIEN_NHAN,   dangChonXacNhanVaDaNhapDu,  thongBaoSaiMa,                      MAN_THONG_BAO},   // chưa đủ 6 ô: không lệnh nào khớp -> bỏ qua
    {MAN_NHAP_MA,   SU_KIEN_NHAN,   dangChonOMa,                batTatSuaO,                         MAN_NHAP_MA},   // ở lại màn
    {MAN_NHAP_MA,   SU_KIEN_HET_GIO,dieuKienLuonDung,           hanhDongKhongLamGi,                 MAN_CHINH},

//  ---- 08 QUẢN TRỊ: [Quay lại] [Quản lý ngăn] [Cấu hình quản trị - chưa viết] ----
    {MAN_QUAN_TRI,  SU_KIEN_NHAN,   dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_CHINH},
    {MAN_QUAN_TRI,  SU_KIEN_NHAN,   dangChonNutGiua,    chonNganDauTien,                            MAN_CHON_NGAN},
    {MAN_QUAN_TRI,  SU_KIEN_HET_GIO,dieuKienLuonDung,   hanhDongKhongLamGi,                         MAN_CHINH},

//  ---- 09 CHỌN NGĂN: [Quay lại] [ô ngăn 1] [ô ngăn 2] [ô ngăn 3] ----
    {MAN_CHON_NGAN, SU_KIEN_NHAN,   dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_QUAN_TRI},
    {MAN_CHON_NGAN, SU_KIEN_NHAN,   dangChonONgan,      chonNganTheoONganDangChon,                  MAN_QUAN_LY_NGAN},
    {MAN_CHON_NGAN, SU_KIEN_HET_GIO,dieuKienLuonDung,   hanhDongKhongLamGi,                         MAN_CHINH},

//  ---- 10 QUẢN LÝ NGĂN: [Quay lại] [Mở ngăn] [Thu hồi] ----
    {MAN_QUAN_LY_NGAN,SU_KIEN_NHAN, dangChonNutTrai,    hanhDongKhongLamGi,                         MAN_CHON_NGAN},
    {MAN_QUAN_LY_NGAN,SU_KIEN_NHAN, dangChonNutGiua,    moKhoaNganDeQuanTri,                        MAN_CHO_MO_CUA},
    {MAN_QUAN_LY_NGAN,SU_KIEN_NHAN, dangChonNutPhai,    thuHoiNgan,                                 MAN_THONG_BAO},
    {MAN_QUAN_LY_NGAN,SU_KIEN_HET_GIO,dieuKienLuonDung, hanhDongKhongLamGi,                         MAN_CHINH},

//  ---- 11 WIFI QR: [Quay lại], điện thoại quét QR để cấp Wi-Fi qua BLE ----
    {MAN_WIFI_QR,   SU_KIEN_NHAN,   dangChonNutTrai,    dungCapWifiTuFSM,                           MAN_CHINH},
    {MAN_WIFI_QR,   SU_KIEN_CAP_WIFI_LOI,dieuKienLuonDung, ghiLoiCapWifi,                           MAN_WIFI_QR},   // ở lại, hiện lý do, chờ gửi lại
    {MAN_WIFI_QR,   SU_KIEN_CAP_WIFI_XONG,dieuKienLuonDung, thongBaoDaKetNoiWifi,                     MAN_THONG_BAO},      // BLE tự tắt
    {MAN_WIFI_QR,   SU_KIEN_HET_GIO,dieuKienLuonDung,   dungCapWifiTuFSM,                           MAN_CHINH},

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
    printf("Chuyen sang man %02d (ngan %d, ly do %d, thong bao %d)\n", manMoi, nganDangThaoTac + 1, lyDoMoNgan, thongBao);
}

static void xuLySuKien (SuKien* suKien) {
    if (suKien->loaiSuKien == SU_KIEN_XOAY) {
        const uint8_t soNutCuaManHinh = soNutCuaMan[manHinh];
        if (manHinh == MAN_NHAP_MA && dangSuaO) {                   // đang sửa ô: xoay đổi số 0..9
            uint8_t* oDangSua = &maDangNhap[nutDangChon - 1];
            *oDangSua = (*oDangSua + suKien->giaTriXoay + 10) % 10;
            printf("Ma dang nhap:");
            for (uint8_t i = 0; i < SO_O_MA; i++) {
                if (maDangNhap[i] == O_CHUA_NHAP) printf(" _");
                else printf(" %d", maDangNhap[i]);
            }
            printf("\n");
        } else if (soNutCuaManHinh > 0) {
            nutDangChon = (nutDangChon + suKien->giaTriXoay + soNutCuaManHinh) % soNutCuaManHinh;
            printf("Con tro %d\n", nutDangChon);
        }
        thoiDiemVaoMan = xTaskGetTickCount();
        return;                                                     // XOAY dừng ở đây
    }
    if (suKien->loaiSuKien == SU_KIEN_NHAN && suKien->giaTriNhan != 0) return;   // thả nút: bỏ qua
    if (suKien->loaiSuKien == SU_KIEN_NGAN) {                       // không return: màn 03 vẫn cần tra bảng
        nganDangMo[suKien->soNgan - 1] = (suKien->giaTriDongMo == MUC_CUA_MO);
        if (!nganDangMo[suKien->soNgan - 1]) thoiDiemDongCua[suKien->soNgan - 1] = xTaskGetTickCount();
        thoiDiemVaoMan = xTaskGetTickCount();                       // có thao tác cửa: đếm lại
    }
    if (suKien->loaiSuKien == SU_KIEN_NGUON_ADAPTER) {              // bảng không có lệnh cho sự kiện này
        coNguonAdapter = suKien->coNguonAdapter;
        printf("Nguon adapter: %s\n", coNguonAdapter ? "CO" : "MAT (chay pin)");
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
        .loiCapWifi      = loiCapWifi,
    };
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
    }

    for (uint8_t i = 0; i < SO_NGAN; i++) {
        trangThai.nganDaLienKet[i] = memcmp(UIDCuaNgan[i], UIDCuaNganTrong, DO_DAI_UID) != 0;
        trangThai.nganDangMo[i] = nganDangMo[i];
        trangThai.nganDangKhoa[i] = nganDangKhoa[i];
    }

    bool daDoi  = memcmp(&trangThai, &daGui, sizeof(TrangThaiHeThong)) != 0;
    bool denHan = xTaskGetTickCount() - thoiDiemGuiCuoi >= pdMS_TO_TICKS(CHU_KY_GUI_MS);
    if (!daDoi && !denHan) return;

    guiTrangThai(trangThai);
    if (manHinh == MAN_WIFI_QR) guiQR(layChuoiQR());   // ESP phụ vẽ QR; gửi kèm mỗi lần để nó khởi động lại vẫn có
    daGui = trangThai;
    thoiDiemGuiCuoi = xTaskGetTickCount();
}

// =====================================================================
// 11. NGỦ
// =====================================================================
// Đưa PN532 vào PowerDown, đặt nguồn đánh thức rồi deep sleep. Không trả về:
// thức dậy là chạy lại app_main từ đầu (UIDCuaNgan còn nguyên nhờ RTC_DATA_ATTR).
static void diNgu () {
    printf("Di ngu: chay pin va %d s khong co tac dong\n", THOI_GIAN_CHO_NGU / 1000);
    nguPN532();
    // IO0 = SW encoder (nhấn: mức thấp), IO1 = DT encoder (xoay: xuống thấp), IO4 = có adapter lại (mức cao)
    esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown((1ULL << GPIO_NUM_0) | (1ULL << GPIO_NUM_1), ESP_GPIO_WAKEUP_GPIO_LOW);
    esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown(1ULL << GPIO_NUM_4, ESP_GPIO_WAKEUP_GPIO_HIGH);
    esp_deep_sleep_start();
}

// Chạy pin và đã đủ THOI_GIAN_CHO_NGU không có tác động -> ngủ
static void kiemTraDiNgu () {
    if (manHinh == MAN_WIFI_QR) return;    // đang cấp Wi-Fi: không ngủ
    if (!coNguonAdapter && xTaskGetTickCount() - thoiDiemSuKienMoiNhatXuatHien >= pdMS_TO_TICKS(THOI_GIAN_CHO_NGU)) {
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
            printf("Ngan %d mo luc khoi dong, da dong du %d s -> khoa\n", i + 1, THOI_GIAN_KHOA_SAU_DONG / 1000);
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
    thoiDiemSuKienMoiNhatXuatHien = xTaskGetTickCount();
    chuyenMan(MAN_CHINH);
    while (1) {
        if (xQueueReceive(hangDoiSuKien, &suKien, pdMS_TO_TICKS(100)) == pdTRUE) {
            // sự kiện mạng (SNTP mỗi phút...) không phải người thao tác -> không tính để hoãn ngủ
            if (suKien.loaiSuKien < SU_KIEN_CAP_WIFI_XONG) thoiDiemSuKienMoiNhatXuatHien = xTaskGetTickCount();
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
    printf("Khoi dong: nguon adapter %s\n", coNguonAdapter ? "CO" : "MAT (chay pin)");
    for (uint8_t i = 0; i < SO_NGAN; i++) {
        nganDangMo[i] = (mucCongTacBanDau[i] == MUC_CUA_MO);
        nganDangKhoa[i] = !nganDangMo[i];                           // cửa đang mở thì để Unlock
        canKhoaSauKhoiDong[i] = nganDangMo[i];                      // ... và tự khóa khi đóng yên đủ 3 s
        printf("Khoi dong: cua ngan %d %s -> servo %s\n", i + 1, nganDangMo[i] ? "MO" : "DONG",
               nganDangKhoa[i] ? "KHOA" : "MO KHOA");
    }
    xTaskCreate(taskFSM, "taskFSM", 4096, NULL, 5, NULL);
}
