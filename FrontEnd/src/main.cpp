#include <Arduino.h>
#include "states_transfer.h"

// RX cho Serial1 phải trùng chân đang nối dây với TX của ESP chính
#define CHAN_RX 2
#define CHAN_TX 5

TrangThaiHeThong trangThaiNhan = {0};

void setup() {
    // 1. Cổng Micro-USB (UART0 - GPIO20/21) dùng riêng để in log lên máy tính
    Serial.begin(115200);

    // 2. Cổng UART1 (RX = GPIO2) dùng riêng để nhận gói tin COBS từ ESP Trái
    Serial1.begin(115200, SERIAL_8N1, CHAN_RX, CHAN_TX);
    Serial1.setTimeout(50);
}

void loop() {
    // Kiểm tra có dữ liệu trong bộ đệm UART1 không
    if (Serial1.available() > 0) {
        uint8_t boDem[32];

        // Tự động gom toàn bộ các byte cho tới khi gặp đúng dấu chốt 0x00
        size_t soByteDoc = Serial1.readBytesUntil(0x00, boDem, sizeof(boDem));

        if (soByteDoc > 0) {
            uint8_t giaiMa[sizeof(boDem)];
            if (cobsGiaiMa(boDem, soByteDoc, giaiMa) == sizeof(TrangThaiHeThong)) {
                memcpy(&trangThaiNhan, giaiMa, sizeof(TrangThaiHeThong));

                Serial.printf("RX OK -> Man hinh: %u | Con tro: %u | DK ngan: %u | Cua: %u | Servo: 0x%02X | Dem nguoc: %u\n",
                  trangThaiNhan.trangThaiManHinh,
                  trangThaiNhan.trangThaiConTro,
                  trangThaiNhan.trangThaiDangKyNgan,
                  trangThaiNhan.trangThaiDongMoCuaNgang,
                  trangThaiNhan.trangThaiServo,
                  trangThaiNhan.thoiGianDemNguoc);
            } else {
                Serial.printf("RX loi: khung %u byte giai ma khong hop le\n", (unsigned)soByteDoc);
            }
        }
    }
}