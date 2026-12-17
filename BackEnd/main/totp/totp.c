#include "totp.h"
#include "esp_random.h"
#include "psa/crypto.h"
#include <stdio.h>
#include <time.h>

// Cách tính một mã TOTP:
//   1. bộ đếm = giờ Unix / 30 (cứ 30 s tăng 1), viết thành 8 byte (byte cao trước)
//   2. H = HMAC-SHA1(secret, bộ đếm) -> 20 byte
//   3. lấy 4 byte trong H bắt đầu từ vị trí (4 bit thấp của H[19]), bỏ bit dấu
//      -> số 31 bit -> lấy 6 chữ số cuối

#define BUOC_GIAY   30

// HMAC-SHA1 bằng thư viện mã hóa có sẵn trong ESP-IDF (mbedTLS, giao diện PSA)
static void hmacSHA1 (const uint8_t* khoa, size_t doDaiKhoa, const uint8_t* duLieu, size_t doDai, uint8_t ra[20]) {
    psa_key_attributes_t thuocTinh = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&thuocTinh, PSA_KEY_TYPE_HMAC);                    // loại khóa: khóa HMAC
    psa_set_key_usage_flags(&thuocTinh, PSA_KEY_USAGE_SIGN_MESSAGE);    // khóa dùng để ký (tính MAC)
    psa_set_key_algorithm(&thuocTinh, PSA_ALG_HMAC(PSA_ALG_SHA_1));     // thuật toán HMAC-SHA1

    mbedtls_svc_key_id_t maKhoa;
    psa_import_key(&thuocTinh, khoa, doDaiKhoa, &maKhoa);               // nạp secret thành khóa tạm
    size_t soByte;
    psa_mac_compute(maKhoa, PSA_ALG_HMAC(PSA_ALG_SHA_1), duLieu, doDai, ra, 20, &soByte);   // tính HMAC
    psa_destroy_key(maKhoa);                                            // hủy khóa tạm
}

static uint32_t tinhTOTP (const uint8_t secret[DO_DAI_SECRET], uint64_t boDem) {
    uint8_t thongDiep[8];
    for (int i = 7; i >= 0; i--) {
        thongDiep[i] = boDem & 0xFF;
        boDem >>= 8;
    }
    uint8_t h[20];
    hmacSHA1(secret, DO_DAI_SECRET, thongDiep, sizeof(thongDiep), h);
    int viTri = h[19] & 0x0F;
    uint32_t so = ((uint32_t)(h[viTri] & 0x7F) << 24) | ((uint32_t)h[viTri + 1] << 16) |
                  ((uint32_t)h[viTri + 2] << 8)       |  (uint32_t)h[viTri + 3];
    return so % 1000000;
}

bool kiemTraTOTP (const uint8_t secret[DO_DAI_SECRET], const uint8_t ma[6]) {
    uint32_t maNhap = 0;
    for (int i = 0; i < 6; i++) maNhap = maNhap * 10 + ma[i];

    uint64_t boDem = (uint64_t)time(NULL) / BUOC_GIAY;
    for (int lech = -1; lech <= 1; lech++) {        // bước trước / hiện tại / sau: bù đồng hồ lệch và thời gian gõ
        if (tinhTOTP(secret, boDem + lech) == maNhap) return true;
    }
    return false;
}

void taoSecretTOTP (uint8_t secret[DO_DAI_SECRET]) {
    esp_fill_random(secret, DO_DAI_SECRET);
}

// App xác thực đọc secret dạng Base32 (chữ A-Z và số 2-7): 20 byte -> 32 ký tự
static void base32 (const uint8_t* vao, size_t doDai, char* ra) {
    static const char BANG[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
    uint32_t dem = 0;
    int soBit = 0, n = 0;
    for (size_t i = 0; i < doDai; i++) {
        dem = (dem << 8) | vao[i];
        soBit += 8;
        while (soBit >= 5) {                        // đủ 5 bit thì ra 1 ký tự
            ra[n++] = BANG[(dem >> (soBit - 5)) & 0x1F];
            soBit -= 5;
        }
    }
    ra[n] = '\0';                                   // 20 byte = 160 bit chia hết cho 5, không dư
}

void taoChuoiQRTOTP (const uint8_t secret[DO_DAI_SECRET], char* chuoi, size_t kichThuoc) {
    char b32[33];
    base32(secret, DO_DAI_SECRET, b32);
    snprintf(chuoi, kichThuoc, "otpauth://totp/TuDo:quantri?secret=%s&issuer=TuDo", b32);
}
