#include "rotary_encoder.h"
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_timer.h"
#include "freertos/idf_additions.h"
#include "hal/gpio_types.h"
#include "su_kien.h"
#include <stdint.h>

// Định nghĩ chân của Rotary encoder
#define CHAN_CLK GPIO_NUM_10
#define CHAN_DT  GPIO_NUM_1
#define CHAN_SW  GPIO_NUM_0
#define THOI_GIAN_ON_DINH  50000           // 50 000 us = 50 ms

// chiều phải: 11 01 00 10 11
// chiều trái: 11 10 00 01 11
//mới:  00   01  10  11
//cũ:00  0   -1  +1   0
//   01 +1    0   0  -1
//   10 -1    0   0  +1
//   11  0   +1  -1   0

static int8_t bangHeSoTrangThaiNac [16] = {
    0,  -1, +1,  0,
    +1,  0,  0, -1,
    -1,  0,  0, +1,
    0,  +1, -1,  0,

};

static QueueHandle_t hangDoiSuKien;
static uint8_t trangThaiNacCu = 0b11;     //(CLK,DT) = (CLK << 1) | DT
static int8_t tongNacXoayDaiSo = 0;             // Tổng nấc xoay đại số
static int64_t thoiDiemSuonTruoc = 0;        // thời điểm sườn trước của SW
static uint8_t mucNutCu = 1;

//Hàm xử lý ngắt từ việc xoay encoder rotary. 
static void IRAM_ATTR ngatXoayEncoder (void *thamSo) {
    uint8_t trangThaiNacMoi = (gpio_get_level(CHAN_CLK) << 1) | gpio_get_level(CHAN_DT);
    if (trangThaiNacMoi == trangThaiNacCu) return;
    
    tongNacXoayDaiSo += bangHeSoTrangThaiNac[(trangThaiNacCu << 2) | trangThaiNacMoi];
    trangThaiNacCu = trangThaiNacMoi;

    if (trangThaiNacMoi == 0b11) {
        SuKien suKienXoay = {
            .loaiSuKien = SU_KIEN_XOAY,
            .giaTriNhan = 0,
        };
        if (tongNacXoayDaiSo >= 2) suKienXoay.giaTriNhan = +1;
        else if (tongNacXoayDaiSo <= -2) suKienXoay.giaTriNhan = -1;
        tongNacXoayDaiSo = 0;
        if (suKienXoay.giaTriNhan != 0) xQueueSendFromISR(hangDoiSuKien, &suKienXoay, NULL);  
        // NULL: thoát ngắt quay về task cũ(thường là task IDLE), task của FSM chờ tới tick sau ( nên trễ tối đa 10 ms).
        // có thể cải thiện để xong task này thfi chuyển qua task FSM ngay: truyền &canDoiTask; nếu = pdTRUE (vừa đánh thức task ưu tiên cao hơn)
        // thì portYIELD_FROM_ISR() để thoát ngắt là chuyển ngay sang FSM.
    };
}

static void IRAM_ATTR ngatNhanEncoder (void*) {
    uint8_t mucNut = gpio_get_level(CHAN_SW);
    if (mucNut == mucNutCu) return;     // lọc nhiễu gai dù không đổi mức

    int64_t thoiDiemSuonHienTai = esp_timer_get_time();
    if ((thoiDiemSuonHienTai - thoiDiemSuonTruoc) > THOI_GIAN_ON_DINH) {
        SuKien suKienNhanNut = {
            .loaiSuKien = SU_KIEN_NHAN,
            .giaTriNhan = gpio_get_level(CHAN_SW),
        };
        thoiDiemSuonTruoc = thoiDiemSuonHienTai;
        mucNutCu = mucNut;
        xQueueSendFromISR(hangDoiSuKien, &suKienNhanNut, NULL);
        
    }

}

void khoiTaoEncoder(QueueHandle_t hangDoi) {
    hangDoiSuKien = hangDoi;
    gpio_config_t cauHinhChanEncoder = {
        .pin_bit_mask   = (1ULL << CHAN_CLK) | (1ULL << CHAN_DT) | (1ULL << CHAN_SW),
        .mode           = GPIO_MODE_INPUT,
        .pull_up_en     = GPIO_PULLUP_ENABLE,
        .pull_down_en   = GPIO_PULLDOWN_DISABLE,
        .intr_type      = GPIO_INTR_ANYEDGE,
    };
    gpio_config(&cauHinhChanEncoder);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(CHAN_CLK, ngatXoayEncoder, NULL);
    gpio_isr_handler_add(CHAN_DT, ngatXoayEncoder, NULL);
    gpio_isr_handler_add(CHAN_SW, ngatNhanEncoder, NULL);
}
