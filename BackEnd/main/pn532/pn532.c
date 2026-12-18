#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include "driver/i2c_types.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "su_kien.h"
#include "log_web/log_web.h"
#include <driver/gpio.h>
#include "pn532.h"

#define CHAN_SDA    GPIO_NUM_2               // định nghĩa chân SDA của bus I2C
#define CHAN_SCL    GPIO_NUM_3               // định nghĩa chân SCL của bus I2c
#define DIA_CHI     0x24            // định nghĩa địa chỉ của PN532 là 0x24
#define TOC_DO      100000          // định nghĩa tốc độ của clock của PN532 là 100 kHz


static i2c_master_bus_handle_t busI2c;      // tạo biến quản lý bus I2c
static i2c_master_dev_handle_t pn532;       // tạo biến quản lý PN532 


// Hàm "chờ frame ACK" dùng để dò các frame xác nhận lệnh từ PN532 sau khi ESP gửi lệnh đến
static void choFrameACK () {
    uint8_t trangThai = 0x00;           // khai báo biến để lưu byte đầu tiên khi esp gửi lệnh đọc
    while (trangThai != 0x01) {         // khi mà byte đầu không phải là 0x01, tức chưa sẵn sàng 
        vTaskDelay(pdMS_TO_TICKS(10));
        i2c_master_receive(pn532, &trangThai, sizeof(trangThai), 10);
    }
}

static void guiLenh (const uint8_t* frameGui, size_t doDaiFrameGui, uint8_t* frameNhan, size_t doDaiFrameNhan) {
    uint8_t ack[7];

    i2c_master_transmit(pn532, frameGui, doDaiFrameGui, 50);
    
    choFrameACK();
    i2c_master_receive(pn532, ack, sizeof(ack),50);
    
    choFrameACK();
    i2c_master_receive(pn532, frameNhan, doDaiFrameNhan, 50);

}

// SAMConfiguration: chuyển PN532 từ LowVbat sang chế độ Normal (Mode = 01)
static const uint8_t SAM_CONFIG [] = { 0x00, 0x00, 0xFF, 0x03, 0xFD, 0xD4, 0x14, 0x01, 0x17, 0x00 };
// RFConfiguration mục 05 MaxRetries: MxRtyPassiveActivation = 00 -> mỗi lệnh 4A chỉ dò 1 lần
static const uint8_t RF_CONFIG [] = { 0x00, 0x00, 0xFF, 0x06, 0xFA, 0xD4, 0x32, 0x05, 0xFF, 0x01, 0x00, 0xF5, 0x00 };
// InListPassiveTarget: dò 1 thẻ type A (106 kbps)
static const uint8_t DO_THE [] = { 0x00, 0x00, 0xFF, 0x04, 0xFC, 0xD4, 0x4A, 0x01, 0x00, 0xE1, 0x00 };
// PowerDown: WakeUpEnable = 0x80 -> cho phép đánh thức bằng I2C (gói I2C đầu tiên tới địa chỉ PN532)
static const uint8_t POWER_DOWN [] = { 0x00, 0x00, 0xFF, 0x03, 0xFD, 0xD4, 0x16, 0x80, 0x96, 0x00 };

// Dò thẻ 1 lần. Có thẻ: chép UID vào uid, trả về độ dài UID. Không có thẻ: trả về 0.
static uint8_t docUid (uint8_t uid[DO_DAI_UID]) {
    uint8_t phanHoi[24];        // trạng thái + frame phản hồi, đủ cho UID dài nhất 10 byte
    guiLenh(DO_THE, sizeof(DO_THE), phanHoi, sizeof(phanHoi));

    if (phanHoi[8] == 0) return 0;          // NbTg = 0: không có thẻ

    uint8_t doDaiUid = phanHoi[13];
    if (doDaiUid != DO_DAI_UID) return 0;       // thẻ 7/10 byte → bỏ qua, coi như không có thẻ
    if (memcmp(&phanHoi[14], "\0\0\0\0", DO_DAI_UID) == 0) return 0;
    memcpy(uid, &phanHoi[14], DO_DAI_UID);
    return doDaiUid;
}

static QueueHandle_t hangDoiSuKien;
static volatile bool yeuCauDungQuetThe = false;     // nguPN532 bật lên để xin dừng task quét
static volatile bool daDungQuetThe = false;         // task quét bật lên khi đã dừng hẳn
static volatile bool coQuetThe = true;              // FSM đặt: true ở màn chính, false ở màn khác

static void taskQuetThe (void*) {
    bool dangNgu = false;               // PN532 đang PowerDown vì không ở màn chính
    uint8_t phanHoi[10];
    while (!yeuCauDungQuetThe) {
        if (!coQuetThe) {               // không ở màn chính: không quét, cho PN532 ngủ (tắt sóng, tắt thạch anh)
            if (!dangNgu) {
                guiLenh(POWER_DOWN, sizeof(POWER_DOWN), phanHoi, sizeof(phanHoi));
                dangNgu = true;
            }
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        if (dangNgu) {                  // về màn chính: gói I2C đầu tiên đánh thức PN532
            i2c_master_probe(busI2c, DIA_CHI, -1);
            vTaskDelay(pdMS_TO_TICKS(5));   // chờ thạch anh PN532 chạy ổn định
            dangNgu = false;
        }
        SuKien suKien;
        suKien.loaiSuKien = SU_KIEN_THE;
        uint8_t doDaiThe = docUid(suKien.giaTriTheUID);
        if (doDaiThe > 0) xQueueSend(hangDoiSuKien, &suKien, 0);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    daDungQuetThe = true;
    vTaskDelete(NULL);
};

// Chuẩn bị ngủ: dừng task quét thẻ, rồi đưa PN532 vào PowerDown (tắt RF, tiết kiệm pin).
// Lần khởi động sau, i2c_master_probe trong khoiTaoPN532 sẽ đánh thức PN532.
void nguPN532 () {
    yeuCauDungQuetThe = true;
    while (!daDungQuetThe) vTaskDelay(pdMS_TO_TICKS(10));      // chờ task quét xong vòng hiện tại

    uint8_t phanHoi[10];        // byte trạng thái + frame phản hồi D5 17 Status
    guiLenh(POWER_DOWN, sizeof(POWER_DOWN), phanHoi, sizeof(phanHoi));
    inLog("PN532 da ngu\n");
}

void datQuetThe (bool coQuet) {
    coQuetThe = coQuet;
}

void khoiTaoPN532 (QueueHandle_t handDoi) {
    i2c_master_bus_config_t cauHinhBusI2c = {  
        .i2c_port   = -1,                   // cấu hình để  esp idf tự chọn port
        .sda_io_num = CHAN_SDA,             // cấu hình dùng chân SDA được định nghĩa ở đầu mục
        .scl_io_num = CHAN_SCL,             // cấu hình dùng chân SCL được định nghĩa ở đầu mục
        .clk_source = I2C_CLK_SRC_DEFAULT,  // cấu hình dùng nguồn clock mặc định
        .glitch_ignore_cnt = 7,             // lọc bớt gai nhiễu, typical value là 7
        .flags.enable_internal_pullup = true,   // kích hoạt điện trở nội kéo lên
    };
    i2c_new_master_bus (&cauHinhBusI2c, &busI2c);   // cấp phát và khởi tạo bus

    i2c_device_config_t cauHinhPN532 = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,  // cấu hình dùng địa chỉ dạng 7 bit
        .device_address = DIA_CHI,              // cấu hình dùng địa chỉ của PN532 được định nghĩa ở đầu mục
        .scl_speed_hz = TOC_DO,                 // cấu hình dùng tốc độ clock được định nghĩa ở đầu mục
    };
    i2c_master_bus_add_device (busI2c, &cauHinhPN532, &pn532);

    while (i2c_master_probe(busI2c, DIA_CHI,-1) != ESP_OK) {
        inLog("Khong co ket noi đến PN532\n");
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    inLog("Da co ket noi đến PN532\n");

    uint8_t phanHoi[10];        // byte trạng thái + frame phản hồi (D5 15 / D5 33, không có dữ liệu)

    guiLenh(SAM_CONFIG, sizeof(SAM_CONFIG), phanHoi, sizeof(phanHoi));
    guiLenh(RF_CONFIG, sizeof(RF_CONFIG), phanHoi, sizeof(phanHoi));
    
    hangDoiSuKien = handDoi;
    xTaskCreate(taskQuetThe, "quetThe", 3072, NULL, 4, NULL);
}