#include "states_transfer.h"
#include <string.h>
#include "driver/uart.h"



size_t cobsMaHoa(const uint8_t *dauVao, size_t doDai, uint8_t *dauRa) {
    size_t viTriDoc = 0;
    size_t viTriGhi = 1;
    size_t viTriMa = 0;
    uint8_t ma = 1;

    while (viTriDoc < doDai) {
        if (dauVao[viTriDoc] == 0) {
            dauRa[viTriMa] = ma;
            ma = 1;
            viTriMa = viTriGhi++;
            viTriDoc++;
        } else {
            dauRa[viTriGhi++] = dauVao[viTriDoc++];
            ma++;
            if (ma == 0xFF) {
                dauRa[viTriMa] = ma;
                ma = 1;
                viTriMa = viTriGhi++;
            }
        }
    }
    dauRa[viTriMa] = ma;
    return viTriGhi;
}

size_t cobsGiaiMa(const uint8_t *dauVao, size_t doDai, uint8_t *dauRa) {
    size_t viTriDoc = 0;
    size_t viTriGhi = 0;

    while (viTriDoc < doDai) {
        uint8_t ma = dauVao[viTriDoc];
        if (ma == 0 || viTriDoc + ma > doDai + 1) {
            return 0;
        }
        viTriDoc++;

        for (uint8_t i = 1; i < ma; i++) {
            dauRa[viTriGhi++] = dauVao[viTriDoc++];
        }
        if (ma < 0xFF && viTriDoc < doDai) {
            dauRa[viTriGhi++] = 0;
        }
    }
    return viTriGhi;
}

void khoiTaoUart () {
    uart_config_t cauHinhUART1 = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };
    uart_driver_install(CONG_UART, 512, 0, 0, NULL, 0);
    uart_param_config(CONG_UART, &cauHinhUART1);
    uart_set_pin(CONG_UART, TX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
}

// Gói = [LOAI_GOI_TRANG_THAI] [struct 22 byte] -> COBS -> thêm 0x00 kết thúc khung -> UART
void guiTrangThai(TrangThaiHeThong trangThai) {
    uint8_t goi[1 + sizeof(TrangThaiHeThong)];
    goi[0] = LOAI_GOI_TRANG_THAI;
    memcpy(&goi[1], &trangThai, sizeof(TrangThaiHeThong));

    uint8_t mangGui[32];                                // COBS: tối đa 23 + 1 byte, cộng 0x00 kết thúc
    size_t doDai = cobsMaHoa(goi, sizeof(goi), mangGui);
    mangGui[doDai++] = 0x00;

    uart_write_bytes(CONG_UART, mangGui, doDai);
}