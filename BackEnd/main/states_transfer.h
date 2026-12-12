#include "driver/uart.h"
#include <stdint.h>
#include <stddef.h>

#define CONG_UART UART_NUM_1
#define TX_PIN 21

typedef struct {
    uint8_t trangThaiManHinh;
    uint8_t trangThaiConTro;
    uint8_t trangThaiDangKyNgan;
    uint8_t trangThaiDongMoCuaNgang;
    uint8_t trangThaiServo;
    uint8_t thoiGianDemNguoc;
    uint8_t trangThaiDuPhong;
} TrangThaiHeThong;

size_t cobsMaHoa(const uint8_t *dauVao, size_t doDai, uint8_t *dauRa);
size_t cobsGiaiMa(const uint8_t *dauVao, size_t doDai, uint8_t *dauRa);

void khoiTaoUart ();
void guiTrangThai(TrangThaiHeThong trangThai);