#pragma once 
#include <stdint.h>

typedef enum {
    SU_KIEN_XOAY = 1,
    SU_KIEN_NHAN = 2,
    SU_KIEN_THE = 3,
}   LoaiSuKien;

typedef struct {
    LoaiSuKien loaiSuKien;
    union {
        int8_t giaTriNhan;
        uint8_t UID [10];
    };
    
} SuKien;
