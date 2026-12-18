#include <Arduino.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <lvgl.h>
#include "lgfx_config.hpp"
#include "states_transfer.h"
#include "servo_ctl.h"
#include "app_ui.h"

extern "C" {
#include "ui/ui.h"
}

// ---------------- Màn hình ----------------
static LGFX manHinh;                        // driver ST7789 (chân khai báo trong lgfx_config.hpp)

// Đèn nền IO3: LEDC kênh 4 -> timer 2, tách khỏi timer 0/1 của servo (50 Hz)
static const int      CHAN_DEN_NEN     = 3;
static const uint8_t  KENH_DEN_NEN     = 4;
static const uint32_t TAN_SO_DEN       = 5000;
static const uint8_t  PHAN_GIAI_DEN    = 8;
static const uint8_t  SANG_BINH_THUONG = 50;    // % độ sáng khi có người dùng (tạm giảm từ 100 để bớt dòng)
static const uint8_t  SANG_CHO         = 20;    // % độ sáng khi lâu không có thao tác
static const uint32_t GIAM_SANG_SAU_MS = 60000; // 60 s không có thao tác / sự kiện -> giảm sáng
static uint8_t  doSangHienTai = 0;
static uint32_t thoiDiemThaoTacCuoi = 0;        // lần cuối trạng thái từ ESP chính thay đổi

// Đặt độ sáng đèn nền theo % (chỉ ghi LEDC khi giá trị khác)
static void datDoSang(uint8_t phanTram) {
    if (phanTram == doSangHienTai) return;
    doSangHienTai = phanTram;
    ledcWrite(CHAN_DEN_NEN, (uint32_t)phanTram * ((1u << PHAN_GIAI_DEN) - 1) / 100);
    Serial.printf("Den nen: %u%%\n", phanTram);
}

#define CHAN_RX 2               // Chân RX để nhận dữ liệu từ ESP chính
#define CHAN_TX -1              // Không dùng TX để cần khai báo -1 để tránh dùng mặc định

// Ngủ: nhả servo, tắt đèn nền và màn hình. Thức khi RX đổi mức (ESP chính gửi gói lại / có điện lại)
static void diNgu() {
    bool rxDangCao = gpio_get_level((gpio_num_t)CHAN_RX);
    Serial.printf("Mat 3 goi lien tiep -> ngu, thuc khi RX %s\n", rxDangCao ? "xuong thap" : "len cao");
    servoNhaTatCa();
    ledcWrite(CHAN_DEN_NEN, 0);
    manHinh.sleep();                                // màn hình ngủ
    ledcDetach(CHAN_DEN_NEN);
    pinMode(CHAN_DEN_NEN, OUTPUT);
    digitalWrite(CHAN_DEN_NEN, LOW);
    gpio_hold_en((gpio_num_t)CHAN_DEN_NEN);         // giữ đèn nền tắt
    gpio_deep_sleep_hold_en();                      // giữ trạng thái chân lúc ngủ
    esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown(1ULL << CHAN_RX,
        rxDangCao ? ESP_GPIO_WAKEUP_GPIO_LOW : ESP_GPIO_WAKEUP_GPIO_HIGH);
    esp_deep_sleep_start();                         // không quay về
}

// LVGL không đủ RAM vẽ cả khung (320x240x2 = 150 KB): vẽ từng dải 24 dòng rồi đẩy ra màn
static const uint32_t RONG = 320;
static const uint32_t CAO  = 240;
static const uint32_t SO_DONG_DEM = 24;
static uint8_t boDemVe[RONG * SO_DONG_DEM * 2];     // RGB565 = 2 byte/điểm

static uint32_t layTickMs() { return millis(); }    // LVGL cần biết thời gian để chạy hiệu ứng

// LVGL vẽ xong một vùng vào boDemVe -> đẩy vùng đó ra màn qua SPI
static void dayRaManHinh(lv_display_t *disp, const lv_area_t *vung, uint8_t *diemAnh) {
    uint32_t rong = lv_area_get_width(vung);
    uint32_t cao  = lv_area_get_height(vung);
    manHinh.pushImage(vung->x1, vung->y1, rong, cao, (lgfx::rgb565_t *)diemAnh);
    lv_display_flush_ready(disp);
}

static void khoiTaoManHinh() {
    manHinh.init();
    manHinh.setRotation(1);                         // xoay ngang 320x240

    ledcAttachChannel(CHAN_DEN_NEN, TAN_SO_DEN, PHAN_GIAI_DEN, KENH_DEN_NEN);
    datDoSang(SANG_BINH_THUONG);

    lv_init();
    lv_tick_set_cb(layTickMs);
    lv_display_t *disp = lv_display_create(RONG, CAO);
    lv_display_set_flush_cb(disp, dayRaManHinh);
    lv_display_set_buffers(disp, boDemVe, NULL, sizeof(boDemVe), LV_DISPLAY_RENDER_MODE_PARTIAL);

    ui_init();                                      // EEZ tạo toàn bộ widget
    uiKhoiTao();                                    // gom con trỏ widget, gắn hiệu ứng
    uiHienThongBao("Đang khởi động", "Vui lòng chờ");
}

TrangThaiHeThong trangThaiNhan = {0};

// Mất 3 gói liền (750 ms) thì ngủ
static const uint32_t NGU_SAU_MS = 3 * 250;
static uint32_t thoiDiemNhanCuoi = 0;
// Tên màn và tên thông báo: thứ tự PHẢI khớp enum ManHinh / ThongBao trong BackEnd/main/fsm/fsm.c
static const char *const TEN_MAN[] = {
    "00 KHOI DONG", "01 MAN CHINH", "02 NGAN MOI", "03 CHO MO CUA", "04 CUA DANG MO",
    "05 THONG BAO", "06 THE DA DK", "07 NHAP MA", "08 QUAN TRI", "09 CHON NGAN", "10 QUAN LY NGAN",
    "11 WIFI QR", "12 MA MOI QR", "13 MA MOI NHAP", "14 WEB", "15 CAU HINH",
};
static const char *const TEN_THONG_BAO[] = {
    "TU DAY", "DA GUI", "MO TAM", "DA TRA", "HET GIO", "SAI MA", "QUAN TRI DA KHOA", "DA THU HOI",
    "DA KET NOI WIFI", "DA LUU MA",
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
    static const char *const TEN_MANG[] = { "WIFI MAT", "WIFI ?", "WIFI OK" };
    Serial.printf(" %s %02u:%02u capWifi %u |", tt.trangThaiMang < 3 ? TEN_MANG[tt.trangThaiMang] : "??",
                  tt.gio, tt.phut, tt.trangThaiCap);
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
    // 0. Bỏ giữ chân đèn nền từ lần ngủ trước
    gpio_deep_sleep_hold_dis();
    gpio_hold_dis((gpio_num_t)CHAN_DEN_NEN);

    // 1. Cổng USB gốc (USB-Serial-JTAG, /dev/ttyACM0) in log lên máy tính
    Serial.begin(115200);
    Serial.setTxTimeoutMs(0);       // máy tính không mở cổng log thì bỏ log, không để loop() bị kẹt

    // 2. Servo: chiếm kênh LEDC 0..2, cả 3 ở trạng thái NHẢ cho tới khi có gói đầu tiên
    servoBatDau();

    // 3. Màn hình: LovyanGFX -> đèn nền -> LVGL -> giao diện EEZ, hiện "Đang khởi động"
    khoiTaoManHinh();

    // 4. UART1 (RX = GPIO2) nhận gói tin COBS từ ESP chính
    Serial1.begin(115200, SERIAL_8N1, CHAN_RX, CHAN_TX);
    Serial1.setTimeout(50);
    thoiDiemNhanCuoi = millis();                    // mốc đếm mất gói
}

// Có thao tác / sự kiện không: trạng thái mới KHÁC trạng thái cũ (xoay, nhấn, thẻ, cửa, nguồn...).
// Bỏ qua các trường tự đổi, không phải do người dùng: đếm ngược, đồng hồ, trạng thái mạng, IP.
static bool coThaoTac(TrangThaiHeThong cu, TrangThaiHeThong moi) {
    cu.soGiayConLai = moi.soGiayConLai = 0;
    cu.gio = moi.gio = 0;
    cu.phut = moi.phut = 0;
    cu.ngay = moi.ngay = 0;
    cu.thang = moi.thang = 0;
    cu.nam = moi.nam = 0;
    cu.trangThaiMang = moi.trangThaiMang = 0;
    memset(cu.ip, 0, sizeof(cu.ip));
    memset(moi.ip, 0, sizeof(moi.ip));
    return memcmp(&cu, &moi, sizeof(TrangThaiHeThong)) != 0;
}

// Đọc một khung từ UART1. Trả về true nếu nhận được trạng thái hợp lệ (đã chép vào trangThaiNhan).
static bool nhanTrangThai() {
    if (Serial1.available() == 0) return false;
    uint8_t boDem[160];                     // đủ cho gói QR (~90 byte)

    // Gom các byte cho tới dấu kết thúc khung 0x00 (không chép 0x00 vào boDem)
    size_t soByteDoc = Serial1.readBytesUntil(0x00, boDem, sizeof(boDem));
    if (soByteDoc == 0) return false;

    // Gói = [loại gói] [struct]
    uint8_t goi[sizeof(boDem)];
    size_t doDaiGoi = cobsGiaiMa(boDem, soByteDoc, goi);
    if (doDaiGoi > 1 && goi[0] == LOAI_GOI_QR) {   // gói QR: thêm '\0' cuối chuỗi rồi đưa cho giao diện
        goi[doDaiGoi] = '\0';
        uiApDungQR((const char *)&goi[1]);
        return false;
    }
    if (doDaiGoi != 1 + sizeof(TrangThaiHeThong) || goi[0] != LOAI_GOI_TRANG_THAI) {
        Serial.printf("RX loi: khung %u byte, giai ma ra %u byte, loai 0x%02X\n",
                      (unsigned)soByteDoc, (unsigned)doDaiGoi, doDaiGoi ? goi[0] : 0);
        return false;
    }
    memcpy(&trangThaiNhan, &goi[1], sizeof(TrangThaiHeThong));
    return true;
}

void loop() {
    TrangThaiHeThong truocDo = trangThaiNhan;
    if (nhanTrangThai()) {
        soGoiNhan++;
        if (coThaoTac(truocDo, trangThaiNhan)) thoiDiemThaoTacCuoi = millis();
        inTrangThai(trangThaiNhan);
        servoDatTrangThai(trangThaiNhan.nganDangKhoa);
        uiApDungTrangThai(trangThaiNhan);
        thoiDiemNhanCuoi = millis();
    } else if (millis() - thoiDiemNhanCuoi > NGU_SAU_MS) {
        diNgu();                                    // không quay về
    }
    servoXuLy();            // đổi từng servo một, cách nhau 250 ms
    datDoSang(millis() - thoiDiemThaoTacCuoi >= GIAM_SANG_SAU_MS ? SANG_CHO : SANG_BINH_THUONG);
    ui_tick();              // tick của EEZ
    lv_timer_handler();     // LVGL chạy hiệu ứng, vẽ lại vùng bị đổi
    delay(5);
}
