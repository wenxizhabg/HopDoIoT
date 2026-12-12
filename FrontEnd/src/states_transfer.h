#ifndef STATES_TRANSFER_H
#define STATES_TRANSFER_H

#include "driver/uart.h"
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CONG_UART UART_NUM_1
#define RX_PIN 2

typedef struct {
    uint8_t trangThaiManHinh;
    uint8_t trangThaiConTro;
    uint8_t trangThaiDangKyNgan;
    uint8_t trangThaiDongMoCuaNgang;
    uint8_t trangThaiServo;
    uint8_t thoiGianDemNguoc;
    uint8_t trangThaiDuPhong;
} TrangThaiHeThong;

size_t cobsGiaiMa(const uint8_t *dauVao, size_t doDai, uint8_t *dauRa);
void khoiTaoUartNhan(void);

#ifdef __cplusplus
}
#endif

#endif // STATES_TRANSFER_H
