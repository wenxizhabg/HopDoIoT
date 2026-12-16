#pragma once
#include "freertos/idf_additions.h"
#include <stdbool.h>

// mucCongTacBanDau: trạng thái đóng mở 3 ngăn lúc khởi động; coNguonAdapterBanDau: có adapter hay không
void khoiTaoFSM (QueueHandle_t hangDoi, const bool mucCongTacBanDau[3], bool coNguonAdapterBanDau);