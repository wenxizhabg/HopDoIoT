#pragma once 
#include <stdint.h>

typedef enum {
    SU_KIEN_XOAY = 1,
    SU_KIEN_NHAN = 2,
    SU_KIEN_THE = 3,
    SU_KIEN_NGAN = 4,
}   LoaiSuKien;

#define DO_DAI_UID 4
typedef struct {
    LoaiSuKien loaiSuKien;
    union {
        int8_t giaTriNhan;
        uint8_t UID [DO_DAI_UID];
        struct {                    // SU_KIEN_NGAN
            uint8_t soNgan;         // ngăn 1..3
            bool giaTriDongMo;   // mức công tắc đọc được (0/1)
        };
    };
    
} SuKien;
