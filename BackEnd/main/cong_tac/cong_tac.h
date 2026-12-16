#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "freertos/idf_additions.h"

void khoiTaoCongTac (QueueHandle_t hangDoi);
bool docMucCongTac (uint8_t chiSoNgan);