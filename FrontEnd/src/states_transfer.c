#include "states_transfer.h"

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

void khoiTaoUartNhan(void) {
    uart_config_t cauHinh = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    uart_driver_install(CONG_UART, 512, 0, 0, NULL, 0);
    uart_param_config(CONG_UART, &cauHinh);
    uart_set_pin(CONG_UART, UART_PIN_NO_CHANGE, RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
}