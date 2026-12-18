#pragma once

#include "freertos/idf_additions.h"
void khoiTaoPN532 (QueueHandle_t hangDoi);
void nguPN532 ();
void datQuetThe (bool coQuet);      // FSM gọi khi đổi màn: chỉ quét ở màn chính, màn khác cho PN532 ngủ