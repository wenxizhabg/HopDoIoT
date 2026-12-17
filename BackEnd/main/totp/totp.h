#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// TOTP (RFC 6238): mã 6 số đổi mỗi 30 s, giống Google Authenticator / Microsoft Authenticator.
// Tủ và điện thoại giữ chung một khóa bí mật (secret); cùng giờ thì cùng ra một mã.

#define DO_DAI_SECRET   20      // 160 bit, độ dài khóa khuyến nghị cho HMAC-SHA1

// Mã nhập (6 số 0..9) có khớp với giờ hiện tại không (chấp nhận lệch ±30 s).
bool kiemTraTOTP (const uint8_t secret[DO_DAI_SECRET], const uint8_t ma[6]);

// Sinh secret ngẫu nhiên (số ngẫu nhiên phần cứng).
void taoSecretTOTP (uint8_t secret[DO_DAI_SECRET]);

// Chuỗi "otpauth://totp/..." để app xác thực quét (chuoi >= 96 byte).
void taoChuoiQRTOTP (const uint8_t secret[DO_DAI_SECRET], char* chuoi, size_t kichThuoc);
