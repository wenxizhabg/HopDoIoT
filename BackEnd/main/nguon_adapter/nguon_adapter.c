#include "driver/gpio.h"
#include "freertos/idf_additions.h"
#include "su_kien.h"
#include "nguon_adapter.h"

#define CHAN_NGUON_ADAPTER  GPIO_NUM_4      //  1 = có adapter, 0 = mất adapter

static QueueHandle_t hangDoiSuKien;
static bool coNguonAdapterCu;

bool docNguonAdapter () {
    return gpio_get_level(CHAN_NGUON_ADAPTER);
}

// Mỗi 20 ms đọc chân nguồn adapter, đổi mức thì gửi sự kiện vào hàng đợi
static void taskDocNguonAdapter (void*) {
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(20));
        bool coNguonAdapterMoi = docNguonAdapter();
        if (coNguonAdapterMoi != coNguonAdapterCu) {           // chỉ gửi khi mức thay đổi
            coNguonAdapterCu = coNguonAdapterMoi;
            SuKien suKienNguonAdapter = {
                .loaiSuKien     = SU_KIEN_NGUON_ADAPTER,
                .coNguonAdapter = coNguonAdapterMoi,
            };
            xQueueSend(hangDoiSuKien, &suKienNguonAdapter, 0);
        }
    }
}

void khoiTaoNguonAdapter (QueueHandle_t hangDoi) {
    hangDoiSuKien = hangDoi;
    gpio_config_t cauHinh = {
        .pin_bit_mask = 1ULL << CHAN_NGUON_ADAPTER,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,          
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&cauHinh);

    coNguonAdapterCu = docNguonAdapter();
    xTaskCreate(taskDocNguonAdapter, "taskDocNguonAdapter", 2048, NULL, 4, NULL);
}
