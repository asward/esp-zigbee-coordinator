#pragma once
#include "esp_zigbee_core.h"
#ifdef __cplusplus
extern "C" {
#endif

void auto_bind_and_configure_device(uint16_t short_addr);
esp_err_t configure_reporting_discovered_attribute(const void *message);

#ifdef __cplusplus
} // extern "C"
#endif
