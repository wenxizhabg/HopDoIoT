#pragma once
#include "freertos/idf_additions.h"

// Trang quản trị: http://<IP của tủ>/quantri (IP hiện ở màn Quản trị trên tủ)
//   - chỉ đăng nhập được khi tủ đang ở màn chính (không ai dùng)
//   - đăng nhập xong tủ hiện "Đang quản trị qua web" tới khi đăng xuất / 30 s không thao tác
void khoiTaoWeb (QueueHandle_t hangDoi);        // gọi sau khoiTaoMang
