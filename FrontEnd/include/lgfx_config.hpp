#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// Mô tả phần cứng màn ST7789 240x320 nối qua SPI2 của ESP32-C3
// Chân theo sơ đồ: SCK=IO7, MOSI=IO6, DC=IO5, CS=IO4, RES nối 3V3
// Đèn nền BL=IO3 KHÔNG khai báo ở đây: main.cpp tự điều khiển bằng LEDC kênh 4
// (với core Arduino >= 3, LovyanGFX bỏ qua pwm_channel và tự lấy kênh trống,
//  có thể rơi vào cùng timer 50 Hz của servo).
class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ST7789 _panel;   // lớp gửi lệnh riêng của chip ST7789
    lgfx::Bus_SPI      _bus;     // lớp truyền dữ liệu: SPI2

public:
    LGFX() {
        {   // Cấu hình bus SPI
            auto cfg = _bus.config();
            cfg.spi_host    = SPI2_HOST;        // SPI đa dụng duy nhất của C3
            cfg.spi_mode    = 0;
            cfg.freq_write  = 40000000;         // 40 MHz
            cfg.pin_sclk    = 7;
            cfg.pin_mosi    = 6;
            cfg.pin_miso    = -1;               // không đọc ngược từ màn
            cfg.pin_dc      = 5;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {   // Cấu hình tấm màn
            auto cfg = _panel.config();
            cfg.pin_cs       = 4;
            cfg.pin_rst      = -1;              // RES nối cứng lên 3V3
            cfg.panel_width  = 240;
            cfg.panel_height = 320;
            cfg.readable     = false;
            cfg.invert       = false;            // đổi thành false nếu màu bị âm bản
            cfg.rgb_order    = false;           // đổi thành true nếu đỏ/xanh dương bị tráo
            _panel.config(cfg);
        }
        setPanel(&_panel);
    }
};