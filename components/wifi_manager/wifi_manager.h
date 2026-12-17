#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_err.h"
#include <stdbool.h>
#include <stddef.h>

#define WIFI_CONNECTED_BIT  BIT0

esp_err_t wifi_manager_init(EventGroupHandle_t event_group);
void wifi_manager_get_timestamp(char *buf, size_t buf_len);
bool wifi_manager_is_connected(void);

#endif // WIFI_MANAGER_H
