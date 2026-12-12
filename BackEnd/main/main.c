#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "states_transfer.h"

void app_main(void) {
    khoiTaoUart();
    TrangThaiHeThong trangThai = {0};

    while (1) {
        trangThai.trangThaiManHinh = (trangThai.trangThaiManHinh + 1) % 6;
        trangThai.trangThaiDongMoCuaNgang = (trangThai.trangThaiDongMoCuaNgang % 3) + 1;
        trangThai.trangThaiServo ^= (1 << 0); // Đảo bit 0 (Servo ngăn 1)

        guiTrangThai(trangThai);
        printf("TX -> Man hinh: %d | Ngan: %d | Khoa: 0x%02X\n",
               trangThai.trangThaiManHinh, trangThai.trangThaiDongMoCuaNgang, trangThai.trangThaiServo);

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}