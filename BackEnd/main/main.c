#include "cong_tac/cong_tac.h"
#include "freertos/idf_additions.h"
#include "fsm/fsm.h"
#include "pn532/pn532.h"
#include "rotary_encoder/rotary_encoder.h"
#include "su_kien.h"

void app_main(void) {
    QueueHandle_t hangDoiSuKien = xQueueCreate(16, sizeof(SuKien));
    khoiTaoEncoder(hangDoiSuKien);
    khoiTaoCongTac(hangDoiSuKien);
    khoiTaoPN532(hangDoiSuKien);
    khoiTaoFSM(hangDoiSuKien);
}