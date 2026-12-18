#include "cong_tac/cong_tac.h"
#include "driver/gpio.h"
#include "esp_system.h"
#include "freertos/idf_additions.h"
#include "fsm/fsm.h"
#include "log_web/log_web.h"
#include "mang/mang.h"
#include "nguon_adapter/nguon_adapter.h"
#include "pn532/pn532.h"
#include "rotary_encoder/rotary_encoder.h"
#include "su_kien.h"
#include "states_transfer.h"
#include "web/web.h"

// Cấp điện, reset hay thức dậy từ deep sleep đều chạy lại từ đây.
void app_main(void) {
    gpio_deep_sleep_hold_dis();             // bỏ giữ chân từ lần ngủ trước
    // 1 = cấp điện, 3 = reset mềm, 4 = panic, 5/6/7 = watchdog, 8 = thức từ deep sleep, 9 = brownout (sụt áp), 11 = USB
    inLog("Khoi dong: ly do reset %d\n", esp_reset_reason());
    QueueHandle_t hangDoiSuKien = xQueueCreate(16, sizeof(SuKien));

    // 1. Cấu hình đầu vào trạng thái rồi ĐỌC NGAY (các task chỉ báo khi đổi)
    khoiTaoCongTac(hangDoiSuKien);
    khoiTaoNguonAdapter(hangDoiSuKien);
    bool mucCongTacBanDau[3];
    for (uint8_t i = 0; i < 3; i++) mucCongTacBanDau[i] = docMucCongTac(i);

    // 2. UART sang ESP phụ (FSM gửi trạng thái ngay từ vòng đầu), rồi FSM với trạng thái thật của cửa và nguồn
    khoiTaoUart();
    khoiTaoFSM(hangDoiSuKien, mucCongTacBanDau, docNguonAdapter());

    // 3. Mạng: Wi-Fi đã lưu trong RTC RAM thì tự kết nối rồi lấy giờ SNTP (khởi động hay thức dậy đều vậy).
    //    Đặt trước encoder: nút Quản trị có thể bật cấp Wi-Fi, cần mạng khởi tạo xong.
    khoiTaoMang(hangDoiSuKien);
    khoiTaoWeb(hangDoiSuKien);              // trang quản trị http://<IP>/quantri

    // 4. Các đầu vào thao tác; PN532 để cuối (đánh thức nó có thể mất vài giây)
    khoiTaoEncoder(hangDoiSuKien);
    khoiTaoPN532(hangDoiSuKien);
}
