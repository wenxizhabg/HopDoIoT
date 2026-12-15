#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "states_transfer.h"

#include "su_kien.h"
#include "rotary_encoder/rotary_encoder.h"
#include "pn532/pn532.h"

void app_main(void) {
    QueueHandle_t hangDoiSuKien = xQueueCreate(16, sizeof(SuKien));
    khoiTaoEncoder(hangDoiSuKien);

    khoiTaoPN532(hangDoiSuKien);

    // Code kiểm thử có nhận được queue từ rotary encoder không
    SuKien suKien;
    while (1) {                                   
        if (xQueueReceive(hangDoiSuKien, &suKien, portMAX_DELAY)) {
            if (suKien.loaiSuKien == SU_KIEN_THE) {
                printf("The:");
                for (int i = 0; i < 10; i++) printf(" %02X", suKien.UID[i]);
                printf("\n");
            }
            else printf("Loai %d, gia tri %+d\n", suKien.loaiSuKien, suKien.giaTriNhan);       
        }
    }
}