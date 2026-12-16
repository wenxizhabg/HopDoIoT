#pragma once
#include <stdbool.h>
#include "freertos/idf_additions.h"

// Đọc ngay mức chân nguồn adapter: true = có adapter, false = đang chạy pin.
void khoiTaoNguonAdapter (QueueHandle_t hangDoi);
bool docNguonAdapter ();

