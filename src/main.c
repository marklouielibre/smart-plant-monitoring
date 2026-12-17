#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "monitoring.h"

static const char *TAG = "APP";

#define SAMPLE_PERIOD_MS    5000
#define WIFI_CONNECTED_BIT  BIT0

static QueueHandle_t sensor_queue = NULL;
static QueueHandle_t notify_queue = NULL;
static EventGroupHandle_t net_event_group = NULL;

// Task 1: Periodic Sensor Acquisition (uses vTaskDelayUntil)
static void sensor_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();
    const int sim_adc_profile[] = { 2100, 2100, 2100, 900, 900, 900, 3400, 3400, 3400, 2000, 2000, 2000 };
    const size_t profile_len = sizeof(sim_adc_profile) / sizeof(sim_adc_profile[0]);
    size_t idx = 0;

    while (1) {
        sensor_reading_t reading = {
            .temperature_c = 28.5f,
            .humidity_pct  = 65.0f,
            .raw_adc       = sim_adc_profile[idx % profile_len],
            .valid         = true,
            .timestamp_ms  = esp_timer_get_time() / 1000LL
        };
        idx++;

        if (xQueueSend(sensor_queue, &reading, pdMS_TO_TICKS(100)) != pdPASS) {
            ESP_LOGW(TAG, "sensor_queue full; reading dropped");
        } else {
            ESP_LOGI(TAG, "[SIM] T=%.1f C | RH=%.1f %% | ADC=%d (%d%%)",
                     reading.temperature_c, reading.humidity_pct,
                     reading.raw_adc, adc_to_moisture_pct(reading.raw_adc));
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    }
}

// Task 2: Monitoring & Threshold Evaluation
static void monitor_task(void *arg)
{
    monitor_ctx_t ctx;
    monitor_init(&ctx);

    sensor_reading_t reading;
    notify_event_t event;

    while (1) {
        if (xQueueReceive(sensor_queue, &reading, portMAX_DELAY) == pdPASS) {
            if (monitor_process_reading(&ctx, &reading, &event)) {
                ESP_LOGI(TAG, "Confirmed event: %s | state=%s",
                         event.reason, soil_state_to_str(event.new_state));
                if (xQueueSend(notify_queue, &event, pdMS_TO_TICKS(100)) != pdPASS) {
                    ESP_LOGW(TAG, "notify_queue full; event dropped");
                }
            }
        }
    }
}

// Task 3: Notification Dispatcher (waits for WIFI_CONNECTED_BIT)
static void notify_task(void *arg)
{
    notify_event_t event;

    while (1) {
        if (xQueueReceive(notify_queue, &event, portMAX_DELAY) == pdPASS) {
            xEventGroupWaitBits(net_event_group, WIFI_CONNECTED_BIT,
                                pdFALSE, pdTRUE, portMAX_DELAY);

            ESP_LOGI(TAG,
                     "[DISPATCH] %s | %s | T=%.1f C | RH=%.1f %% | Soil=%s (%d%%) | t=%lld ms",
                     event.plant_id, event.reason,
                     event.temperature_c, event.humidity_pct,
                     soil_state_to_str(event.new_state), event.moisture_pct,
                     (long long)event.timestamp_ms);
        }
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting Smart Plant Monitoring System (Milestone 3)");

    sensor_queue    = xQueueCreate(8, sizeof(sensor_reading_t));
    notify_queue    = xQueueCreate(4, sizeof(notify_event_t));
    net_event_group = xEventGroupCreate();

    // Simulate Wi-Fi connected bit until Wi-Fi manager is added in Milestone 4
    xEventGroupSetBits(net_event_group, WIFI_CONNECTED_BIT);

    xTaskCreate(sensor_task,  "sensor_task",  3072, NULL, 5, NULL);
    xTaskCreate(monitor_task, "monitor_task", 3072, NULL, 4, NULL);
    xTaskCreate(notify_task,  "notify_task",  4096, NULL, 3, NULL);
}
