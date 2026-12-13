#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "states_transfer.h"

#include "su_kien.h"
#include "rotary_encoder.h"
void app_main(void) {
    QueueHandle_t hangDoiSuKien = xQueueCreate(16, sizeof(SuKien));
    khoiTaoEncoder(hangDoiSuKien);

    // Code kiểm thử có nhận được queue từ rotary encoder không
    SuKien suKien;
    while (1) {                                   
        if (xQueueReceive(hangDoiSuKien, &suKien, portMAX_DELAY)) {
            printf("Loai %d, gia tri %+d\n", suKien.loaiSuKien, suKien.giaTri);
        }
    }
}