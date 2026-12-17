#include "cong_tac/cong_tac.h"
#include "freertos/idf_additions.h"
#include "fsm/fsm.h"
#include "nguon_adapter/nguon_adapter.h"
#include "pn532/pn532.h"
#include "rotary_encoder/rotary_encoder.h"
#include "su_kien.h"
#include "states_transfer.h"

// Cấp điện, reset hay thức dậy từ deep sleep đều chạy lại từ đây.
void app_main(void) {
    QueueHandle_t hangDoiSuKien = xQueueCreate(16, sizeof(SuKien));

    // 1. Cấu hình đầu vào trạng thái rồi ĐỌC NGAY (các task chỉ báo khi đổi)
    khoiTaoCongTac(hangDoiSuKien);
    khoiTaoNguonAdapter(hangDoiSuKien);
    bool mucCongTacBanDau[3];
    for (uint8_t i = 0; i < 3; i++) mucCongTacBanDau[i] = docMucCongTac(i);

    // 2. UART sang ESP phụ (FSM gửi trạng thái ngay từ vòng đầu), rồi FSM với trạng thái thật của cửa và nguồn
    khoiTaoUart();
    khoiTaoFSM(hangDoiSuKien, mucCongTacBanDau, docNguonAdapter());

    // 3. Các đầu vào thao tác; PN532 để cuối (đánh thức nó có thể mất vài giây)
    khoiTaoEncoder(hangDoiSuKien);
    khoiTaoPN532(hangDoiSuKien);
}
