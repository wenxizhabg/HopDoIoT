#pragma once
#include <stddef.h>

// Log: in ra UART như printf, đồng thời giữ lại cho trang http://<IP>/log lấy về.
void inLog (const char* dinhDang, ...) __attribute__((format(printf, 1, 2)));

// Chép log mới (chưa ai lấy) vào buf rồi xóa. Trả về số byte.
size_t layLogMoi (char* buf, size_t kichThuoc);
