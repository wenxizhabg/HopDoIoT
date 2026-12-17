/*
 * servo_ctl.cpp - PWM 50 Hz cho 3 servo bằng LEDC (lấy từ project mẫu DuAnCuoiKy_FrontEnd).
 *
 * Vì sao đổi từng servo một: 3 servo cùng khởi động sẽ kéo dòng lớn, sụt áp
 * làm ESP reset. servoXuLy() mỗi lần chỉ đổi 1 servo, cách nhau 250 ms.
 */
#include <Arduino.h>
#include "servo_ctl.h"
#include <stdint.h>

enum LenhServo : uint8_t {
    SERVO_NHA     = 0,   // tắt xung PWM để servo không giữ lực: lúc khởi động, mất liên kết
    SERVO_KHOA    = 1,   // Lock
    SERVO_MO_KHOA = 2    // Unlock
};
// ---------------- Phần cứng (theo sơ đồ) ----------------
static const uint8_t CHAN[3] = {10, 0, 1};   // servo ngăn 1 / 2 / 3

// Kênh LEDC chọn tay: mỗi servo một kênh riêng (kênh = duty riêng, chung kênh = chạy chung).
// Timer do Arduino-ESP32 (core 3.x) tự chọn: kênh cùng tần số + độ phân giải dùng chung
// một timer, nên 3 servo (50 Hz, 14 bit) chung 1 timer; đèn nền (5 kHz, kênh 4) được
// xếp sang timer khác. Hai tần số khác nhau KHÔNG thể dùng chung một timer.
static const uint8_t  KENH[3] = {0, 1, 2};
static const uint32_t TAN_SO = 50;           // chu kỳ 20 ms
static const uint8_t  DO_PHAN_GIAI = 14;     // 16384 bước -> ~1.2 us mỗi bước

// Độ rộng xung (us) cho từng ngăn
static const uint16_t XUNG_KHOA_US[3]    = {2000, 2000, 2000};
static const uint16_t XUNG_MO_KHOA_US[3] = {1000, 1000, 1000};

static const uint32_t KHOANG_CACH_MS = 250;  // các servo đổi vị trí cách nhau để tránh cùng chạy khiến dòng quá lớn

static uint8_t  mucTieu[3];         // lệnh ESP chính muốn
static uint8_t  dangAp[3];          // lệnh đang xuất ra chân
static uint32_t lanDoiCuoi = 0;

static uint32_t usSangDuty(uint16_t us) {
    return (uint32_t)us * ((1u << DO_PHAN_GIAI) - 1) / 20000u;
}

// Xuất ngay lệnh c ra servo i
static void xuatLenh(int i, uint8_t lenhServo) {
    uint32_t duty = 0;                                    // NHA: chân giữ mức thấp, không xung
    if (lenhServo == SERVO_KHOA)    duty = usSangDuty(XUNG_KHOA_US[i]);
    if (lenhServo == SERVO_MO_KHOA) duty = usSangDuty(XUNG_MO_KHOA_US[i]);
    ledcWrite(CHAN[i], duty);
    dangAp[i] = lenhServo;
    Serial.printf("Servo ngan %d: %s\n", i + 1,
                  lenhServo == SERVO_KHOA ? "LOCK" : lenhServo == SERVO_MO_KHOA ? "UNLOCK" : "NHA");
}

void servoBatDau() {
    for (int i = 0; i < 3; i++) {
        if (ledcAttachChannel(CHAN[i], TAN_SO, DO_PHAN_GIAI, KENH[i]) == false)
            Serial.printf("servo %d: ledcAttachChannel loi\n", i + 1);
        mucTieu[i] = SERVO_NHA;
        xuatLenh(i, SERVO_NHA);
    }
}

void servoDatTrangThai(const bool dangKhoa[3]) {
    for (int i = 0; i < 3; i++) mucTieu[i] = dangKhoa[i] ? SERVO_KHOA : SERVO_MO_KHOA;
}

void servoNhaTatCa() {
    for (int i = 0; i < 3; i++) {
        mucTieu[i] = SERVO_NHA;
        if (dangAp[i] != SERVO_NHA) xuatLenh(i, SERVO_NHA);
    }
}

void servoXuLy() {
    if (millis() - lanDoiCuoi < KHOANG_CACH_MS) return;
    for (int i = 0; i < 3; i++) {
        if (mucTieu[i] != dangAp[i]) {      // mỗi lượt chỉ đổi MỘT servo
            xuatLenh(i, mucTieu[i]);
            lanDoiCuoi = millis();
            return;
        }
    }
}
