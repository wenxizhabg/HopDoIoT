#include "driver/gpio.h"
#include "freertos/idf_additions.h"
#include "hal/gpio_types.h"
#include "soc/gpio_num.h"
#include <stdint.h>
#include "su_kien.h"
#include "cong_tac.h"

#define SO_NGAN     3
// Lần lượt là các chân của nút nhấn Encoder, công tắc hành trình ở ngăn 1, 2, 3
static const gpio_num_t chanNutNhan [] = {GPIO_NUM_7, GPIO_NUM_6, GPIO_NUM_5};
static bool trangThaiDongMo [SO_NGAN] = {};
static QueueHandle_t hangDoiSuKien;

bool docMucCongTac (uint8_t chiSoNgan) {
    return gpio_get_level(chanNutNhan[chiSoNgan]);
}

// Mỗi 20 ms đọc 3 công tắc, ngăn nào đổi mức thì gửi sự kiện vào hàng đợi
static void taskDocCongTac (void*) {
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(20));
        for (uint8_t i = 0; i < SO_NGAN; i++) {
            bool mucMoi = gpio_get_level(chanNutNhan[i]);
            if (mucMoi != trangThaiDongMo[i]) {         // chỉ gửi khi mức thay đổi
                trangThaiDongMo[i] = mucMoi;
                SuKien suKienNgan = {
                    .loaiSuKien   = SU_KIEN_NGAN,
                    .soNgan       = i + 1,
                    .giaTriDongMo = mucMoi,
                };
                xQueueSend(hangDoiSuKien, &suKienNgan, 0);
            }
        }
    }
}

void khoiTaoCongTac (QueueHandle_t hangDoi) {
    hangDoiSuKien = hangDoi;
    for (uint8_t i = 0; i < SO_NGAN; i++) gpio_hold_dis(chanNutNhan[i]);       // bỏ giữ chân từ lần ngủ trước
    int64_t pinBitMask = 0;
    for (uint8_t i = 0; i < SO_NGAN; i++) pinBitMask |= (1ULL << chanNutNhan[i]); 
    gpio_config_t cauHinh = {
        .pin_bit_mask = pinBitMask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config (&cauHinh);

    for (uint8_t i = 0; i < SO_NGAN; i++) trangThaiDongMo[i] = gpio_get_level(chanNutNhan[i]);
    xTaskCreate(taskDocCongTac, "Task doc nut nhan", 2048, NULL, 4, NULL);
}
// Trước deep sleep: bỏ kéo lên, tắt đầu vào để công tắc không tốn điện
void nguCongTac () {
    for (uint8_t i = 0; i < SO_NGAN; i++) {
        gpio_pullup_dis(chanNutNhan[i]);
        gpio_set_direction(chanNutNhan[i], GPIO_MODE_DISABLE);
        gpio_hold_en(chanNutNhan[i]);
    }
}
