#pragma once 
#include <stdint.h>

typedef enum {
    SU_KIEN_XOAY = 1,
    SU_KIEN_NHAN = 2,
}   LoaiSuKien;

typedef struct {
    LoaiSuKien loaiSuKien;
    int8_t giaTri;
} SuKien;
