#pragma once
#include <cstdint>
#define ESP_OK 0
typedef struct { uint32_t depth; uint32_t bt[16]; } esp_core_dump_bt_info_t;
typedef struct { char exc_task[16]; uint32_t exc_pc; esp_core_dump_bt_info_t exc_bt_info; } esp_core_dump_summary_t;
int esp_core_dump_image_check(); int esp_core_dump_get_summary(esp_core_dump_summary_t *); void esp_core_dump_image_erase();
