// Minimal stand-in for esphome/core/log.h: it only counts the warnings.
#pragma once
inline int stub_warnings = 0;
#define ESP_LOGE(...)
#define ESP_LOGW(...) (stub_warnings++)
#define ESP_LOGI(...)
#define ESP_LOGD(...)
