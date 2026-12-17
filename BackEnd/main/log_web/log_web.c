#include "log_web.h"
#include "freertos/FreeRTOS.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static char logMoi[2048];                       // log chưa được trang web lấy
static size_t doDaiLog;
static portMUX_TYPE khoaLog = portMUX_INITIALIZER_UNLOCKED;    // nhiều task cùng ghi

void inLog (const char* dinhDang, ...) {
    char dong[160];
    va_list thamSo;
    va_start(thamSo, dinhDang);
    int doDai = vsnprintf(dong, sizeof(dong), dinhDang, thamSo);
    va_end(thamSo);
    if (doDai > (int)sizeof(dong) - 1) doDai = sizeof(dong) - 1;       // dòng dài quá thì cắt

    fputs(dong, stdout);                                                // UART như printf
    taskENTER_CRITICAL(&khoaLog);
    if (doDaiLog + doDai > sizeof(logMoi)) doDaiLog = 0;               // không ai xem, đầy rồi: bỏ log cũ
    memcpy(logMoi + doDaiLog, dong, doDai);
    doDaiLog += doDai;
    taskEXIT_CRITICAL(&khoaLog);
}

size_t layLogMoi (char* buf, size_t kichThuoc) {
    taskENTER_CRITICAL(&khoaLog);
    size_t doDai = doDaiLog < kichThuoc ? doDaiLog : kichThuoc;
    memcpy(buf, logMoi, doDai);
    doDaiLog = 0;
    taskEXIT_CRITICAL(&khoaLog);
    return doDai;
}
