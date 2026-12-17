#include <Arduino.h>
#include "states_transfer.h"
#include "servo_ctl.h"

#define CHAN_RX 2               // Chân RX để nhận dữ liệu từ ESP chính
#define CHAN_TX -1              // Không dùng TX để cần khai báo -1 để tránh dùng mặc định
TrangThaiHeThong trangThaiNhan = {0};

// ESP chính gửi 250 ms/gói: quá 1 s không có gói hợp lệ -> coi như mất liên kết, nhả servo
static const uint32_t MAT_LIEN_KET_MS = 1000;
static uint32_t thoiDiemNhanCuoi = 0;
static bool dangMatLienKet = true;          // chưa nhận gói nào = chưa có liên kết
// Tên màn và tên thông báo: thứ tự PHẢI khớp enum ManHinh / ThongBao trong BackEnd/main/fsm/fsm.c
static const char *const TEN_MAN[] = {
    "00 KHOI DONG", "01 MAN CHINH", "02 NGAN MOI", "03 CHO MO CUA", "04 CUA DANG MO",
    "05 THONG BAO", "06 THE DA DK", "07 NHAP MA", "08 QUAN TRI", "09 CHON NGAN", "10 QUAN LY NGAN",
};
static const char *const TEN_THONG_BAO[] = {
    "TU DAY", "DA GUI", "MO TAM", "DA TRA", "HET GIO", "SAI MA", "QUAN TRI DA KHOA", "DA THU HOI",
};
#define SO_PHAN_TU(mang) (sizeof(mang) / sizeof(mang[0]))

static uint32_t soGoiNhan = 0;              // đếm gói hợp lệ

// In MỌI gói nhận được, mỗi gói một dòng (mỗi ngăn: liên kết / cửa / servo)
static void inTrangThai(const TrangThaiHeThong &tt) {
    Serial.printf("#%lu t=%lums | %s", (unsigned long)soGoiNhan, (unsigned long)millis(),
                  tt.manHinh < SO_PHAN_TU(TEN_MAN) ? TEN_MAN[tt.manHinh] : "??");
    if (tt.manHinh == 5) {                                          // 05 THÔNG BÁO
        Serial.printf(" (%s)", tt.thongBao < SO_PHAN_TU(TEN_THONG_BAO) ? TEN_THONG_BAO[tt.thongBao] : "??");
    }
    Serial.printf(" | tro %u | k %d | N %us | %s |", tt.nutDangChon, tt.nganDangThaoTac + 1,
                  tt.soGiayConLai, tt.coNguonAdapter ? "ADAPTER" : "PIN");
    for (int i = 0; i < 3; i++) {
        Serial.printf(" N%d %s/%s/%s", i + 1,
                      tt.nganDaLienKet[i] ? "LIENKET" : "TRONG",
                      tt.nganDangMo[i]    ? "OPEN"    : "CLOSE",
                      tt.nganDangKhoa[i]  ? "LOCK"    : "UNLOCK");
    }
    Serial.print(" | ma");
    for (int i = 0; i < SO_O_MA; i++) {
        if (tt.maDangNhap[i] == O_CHUA_NHAP) Serial.print(" _");
        else Serial.printf(" %u", tt.maDangNhap[i]);
    }
    Serial.printf("%s\n", tt.dangSuaO ? " (dang sua)" : "");
}

void setup() {
    // 1. Cổng USB gốc (USB-Serial-JTAG, /dev/ttyACM0) in log lên máy tính
    Serial.begin(115200);
    Serial.setTxTimeoutMs(0);       // máy tính không mở cổng log thì bỏ log, không để loop() bị kẹt

    // 2. Servo: chiếm kênh LEDC 0..2, cả 3 ở trạng thái NHẢ cho tới khi có gói đầu tiên
    servoBatDau();

    // 3. UART1 (RX = GPIO2) nhận gói tin COBS từ ESP chính
    Serial1.begin(115200, SERIAL_8N1, CHAN_RX, CHAN_TX);
    Serial1.setTimeout(50);
}

// Đọc một khung từ UART1. Trả về true nếu nhận được trạng thái hợp lệ (đã chép vào trangThaiNhan).
static bool nhanTrangThai() {
    if (Serial1.available() == 0) return false;
    uint8_t boDem[32];

    // Gom các byte cho tới dấu kết thúc khung 0x00 (không chép 0x00 vào boDem)
    size_t soByteDoc = Serial1.readBytesUntil(0x00, boDem, sizeof(boDem));
    if (soByteDoc == 0) return false;

    // Gói = [loại gói] [struct]
    uint8_t goi[sizeof(boDem)];
    size_t doDaiGoi = cobsGiaiMa(boDem, soByteDoc, goi);
    if (doDaiGoi != 1 + sizeof(TrangThaiHeThong) || goi[0] != LOAI_GOI_TRANG_THAI) {
        Serial.printf("RX loi: khung %u byte, giai ma ra %u byte, loai 0x%02X\n",
                      (unsigned)soByteDoc, (unsigned)doDaiGoi, doDaiGoi ? goi[0] : 0);
        return false;
    }
    memcpy(&trangThaiNhan, &goi[1], sizeof(TrangThaiHeThong));
    return true;
}

void loop() {
    if (nhanTrangThai()) {
        soGoiNhan++;
        inTrangThai(trangThaiNhan);
        servoDatTrangThai(trangThaiNhan.nganDangKhoa);
        thoiDiemNhanCuoi = millis();
        if (dangMatLienKet) { dangMatLienKet = false; Serial.println("Lien ket: da ket noi"); }
    } else if (!dangMatLienKet && millis() - thoiDiemNhanCuoi > MAT_LIEN_KET_MS) {
        dangMatLienKet = true;
        Serial.println("Lien ket: MAT (qua 1 s khong co goi) -> nha ca 3 servo");
        servoNhaTatCa();
    }
    servoXuLy();            // đổi từng servo một, cách nhau 250 ms
}
