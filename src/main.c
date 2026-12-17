#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "MAIN";

void app_main(void)
{
    ESP_LOGI(TAG, "Smart Plant Monitoring System (ESP-IDF) booted successfully.");

    while (1) {
        ESP_LOGI(TAG, "Heartbeat - FreeRTOS scheduler is running.");
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
