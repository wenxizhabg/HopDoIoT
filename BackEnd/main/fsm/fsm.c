#include "fsm/fsm.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "su_kien.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define SO_NGAN     3

typedef enum {
    MAN_KHOI_DONG,      MAN_CHINH,      MAN_NGAN_MOI,   MAN_CHO_MO_CUA,
    MAN_CUA_DANG_MO,    MAN_THONG_BAO,  MAN_THE_DA_DK,
} ManHinh;

static QueueHandle_t hangDoiSuKien;
static ManHinh manHinh = MAN_KHOI_DONG;

typedef enum {
    TB_TU_DAY,      // tủ đầy
    TB_DA_GUI,      // đã gửi
    TB_MO_TAM,      // mở tạm
    TB_DA_TRA,      // đã trả
    TB_HET_GIO,     // hết giờ
} ThongBao;

static uint8_t UIDCuaNgan [SO_NGAN] [DO_DAI_UID] = {};     // UID chủ của từng ngăn; toàn 0 = ngăn trống
static uint8_t UIDDangThaoTac [DO_DAI_UID] = {};            // UID của thẻ đang thao tác (4 byte)
static const uint8_t UIDCuaNganTrong [DO_DAI_UID] = {};    // UID toàn 0: dấu hiệu ngăn trống
static int8_t nganDangThaoTac;                     // Biến lưu trạng thái đang thao tác với ngăn nào
static ThongBao thongBao;


// Tra cứu: tìm ngăn đang liên kết với UID cho trước.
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

// [ĐIỀU KIỆN] Thẻ vừa quét đã liên kết với một ngăn chưa. Chỉ đọc, không sửa biến nào.
static bool laUIDDaLienKet (SuKien* suKien) {
    return timNganLienKetVoiUID(suKien->UID) >= 0;
}
// [ĐIỀU KIỆN] Tủ còn ngăn trống không. Chỉ đọc, không sửa biến nào.
static bool conNganTrong (SuKien* suKien) {
    return timNganTrong() >=0;
}

static bool dieuKienLuonDung (SuKien* suKien) {
    return true;
}


// [HÀNH ĐỘNG]
static void chonNganDangThaoTacTheoUIDTrongSuKien (SuKien* suKien) {
    memcpy(UIDDangThaoTac, suKien->UID, DO_DAI_UID);
    nganDangThaoTac = timNganLienKetVoiUID(suKien->UID);
}

static void chonNganDangThaoTacChoUIDMoi (SuKien* suKien) {
    memcpy(UIDDangThaoTac, suKien->UID, DO_DAI_UID);
    nganDangThaoTac = timNganTrong();
}

static void thongBaoTuDay (SuKien* suKien) {
    thongBao = TB_TU_DAY;
}

static void hanhDongKhongLamGi (SuKien* suKien) {
    return;
}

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
    {MAN_CHINH,     SU_KIEN_THE,    laUIDDaLienKet, chonNganDangThaoTacTheoUIDTrongSuKien,      MAN_THE_DA_DK},
    {MAN_CHINH,     SU_KIEN_THE,    conNganTrong,   chonNganDangThaoTacChoUIDMoi,               MAN_NGAN_MOI},
    {MAN_CHINH,     SU_KIEN_THE,    dieuKienLuonDung,       thongBaoTuDay,                              MAN_THONG_BAO},
};
#define SO_LENH_DIEU_HUONG (sizeof(bangDieuHuong)/sizeof(bangDieuHuong[0]))

// Nơi DUY NHẤT đổi màn: gán màn mới và in log.
static void chuyenMan (ManHinh manMoi) {
    manHinh = manMoi;
    printf("Chuyen sang man %02d\n", manMoi);
}

static void xuLySuKien (SuKien* suKien) {
    for (int i = 0; i < SO_LENH_DIEU_HUONG; i++) {
        const DieuHuong* dieuHuong = &bangDieuHuong[i];
        if (dieuHuong->manHienTai == manHinh && dieuHuong->loaiSuKien == suKien->loaiSuKien && dieuHuong->dieuKien(suKien) == true) {
            dieuHuong->hanhDong(suKien);
            chuyenMan(dieuHuong->manTiepTheo);
            return;
        }
    }
}

// Task FSM: vào màn chính, rồi lặp lại việc chờ sự kiện từ hàng đợi (tối đa 100 ms) và xử lý.
static void taskFSM (void*) {
    SuKien suKien;
    chuyenMan(MAN_CHINH);
    while (1) {
        if (xQueueReceive(hangDoiSuKien, &suKien, pdMS_TO_TICKS(100)) == pdTRUE) {
            printf("Da co su kien \n");
            xuLySuKien(&suKien);
        }
    }
}

// Lưu hàng đợi sự kiện chung và tạo task FSM (ưu tiên 5, cao hơn các task đầu vào).
void khoiTaoFSM(QueueHandle_t hangDoi) {
    hangDoiSuKien = hangDoi;
    xTaskCreate(taskFSM, "taskFSM", 4096, NULL, 5, NULL);
}