#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_rom_sys.h"
#include "monitoring.h"
#include "wifi_manager.h"
#include "notifications.h"

static const char *TAG = "APP";

#define SAMPLE_PERIOD_MS    5000
#define SOIL_ADC_CHANNEL    ADC_CHANNEL_6   // GPIO 34 (D34) - potentiometer
#define DHT11_GPIO          GPIO_NUM_4      // GPIO 4  (D4)  - DHT11 data

static QueueHandle_t sensor_queue = NULL;
static QueueHandle_t notify_queue = NULL;
static EventGroupHandle_t net_event_group = NULL;
static adc_oneshot_unit_handle_t s_adc_handle = NULL;

static void sensors_init(void)
{
    adc_oneshot_unit_init_cfg_t init_cfg = {
        .unit_id = ADC_UNIT_1,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_cfg, &s_adc_handle));

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc_handle, SOIL_ADC_CHANNEL, &chan_cfg));

    gpio_set_direction(DHT11_GPIO, GPIO_MODE_INPUT_OUTPUT_OD);
    gpio_set_level(DHT11_GPIO, 1);
}

static int read_soil_adc(void)
{
    int raw = 0;
    if (adc_oneshot_read(s_adc_handle, SOIL_ADC_CHANNEL, &raw) != ESP_OK) {
        return 0;
    }
    return raw; // 0 (dry) to 4095 (wet)
}

static portMUX_TYPE s_dht_mux = portMUX_INITIALIZER_UNLOCKED;

static esp_err_t read_dht11(float *out_temp_c, float *out_rh)
{
    uint8_t data[5] = {0};
    esp_err_t err = ESP_OK;

    // Start signal: pull low >= 18 ms (outside critical section so FreeRTOS stays happy)
    gpio_set_direction(DHT11_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(DHT11_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    // Disable interrupts during microsecond-sensitive handshake and 40-bit read
    portENTER_CRITICAL(&s_dht_mux);

    gpio_set_level(DHT11_GPIO, 1);
    esp_rom_delay_us(30);
    gpio_set_direction(DHT11_GPIO, GPIO_MODE_INPUT);

    // Wait for DHT11 response (80us low, 80us high)
    int t = 0;
    while (gpio_get_level(DHT11_GPIO) == 1) { if (++t > 100) { err = ESP_ERR_TIMEOUT; goto done; } esp_rom_delay_us(1); }
    t = 0;
    while (gpio_get_level(DHT11_GPIO) == 0) { if (++t > 100) { err = ESP_ERR_TIMEOUT; goto done; } esp_rom_delay_us(1); }
    t = 0;
    while (gpio_get_level(DHT11_GPIO) == 1) { if (++t > 100) { err = ESP_ERR_TIMEOUT; goto done; } esp_rom_delay_us(1); }

    // Read 40 bits (5 bytes)
    for (int i = 0; i < 40; i++) {
        t = 0;
        while (gpio_get_level(DHT11_GPIO) == 0) { if (++t > 100) { err = ESP_ERR_TIMEOUT; goto done; } esp_rom_delay_us(1); }
        int high_us = 0;
        while (gpio_get_level(DHT11_GPIO) == 1) {
            if (++high_us > 100) break;
            esp_rom_delay_us(1);
        }
        data[i / 8] <<= 1;
        if (high_us > 40) {
            data[i / 8] |= 1;
        }
    }

done:
    portEXIT_CRITICAL(&s_dht_mux);

    if (err != ESP_OK) {
        return err;
    }

    // Verify checksum
    if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4]) {
        return ESP_ERR_INVALID_CRC;
    }

    *out_rh     = (float)data[0] + (float)data[1] * 0.1f;
    *out_temp_c = (float)data[2] + (float)data[3] * 0.1f;
    return ESP_OK;
}

// Task 1: Periodic Sensor Acquisition (real potentiometer on D34 + DHT11 on D4)
static void sensor_task(void *arg)
{
    sensors_init();
    TickType_t last_wake = xTaskGetTickCount();
    float last_temp = 0.0f;
    float last_rh = 0.0f;

    while (1) {
        int raw_adc = read_soil_adc();
        float temp_c = last_temp;
        float rh_pct = last_rh;
        esp_err_t dht_err = read_dht11(&temp_c, &rh_pct);
        if (dht_err == ESP_OK) {
            last_temp = temp_c;
            last_rh = rh_pct;
        } else {
            ESP_LOGW(TAG, "DHT11 read warning (%s); reusing last reading", esp_err_to_name(dht_err));
        }

        sensor_reading_t reading = {
            .temperature_c = last_temp,
            .humidity_pct  = last_rh,
            .raw_adc       = raw_adc,
            .valid         = true,
            .timestamp_ms  = esp_timer_get_time() / 1000LL
        };

        if (xQueueSend(sensor_queue, &reading, pdMS_TO_TICKS(100)) != pdPASS) {
            ESP_LOGW(TAG, "sensor_queue full; reading dropped");
        } else {
            ESP_LOGI(TAG, "[LIVE] T=%.1f C | RH=%.1f %% | ADC=%d (%d%%)",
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
    char ts_buf[32];

    while (1) {
        if (xQueueReceive(notify_queue, &event, portMAX_DELAY) == pdPASS) {
            xEventGroupWaitBits(net_event_group, WIFI_CONNECTED_BIT,
                                pdFALSE, pdTRUE, portMAX_DELAY);

            wifi_manager_get_timestamp(ts_buf, sizeof(ts_buf));
            ESP_LOGI(TAG, "Dispatching confirmed event at %s", ts_buf);
            notify_dispatch_all(&event, ts_buf);
        }
    }
}

void app_main(void)
{
    esp_log_level_set("wifi", ESP_LOG_WARN);
    ESP_LOGI(TAG, "Starting Smart Plant Monitoring System (Milestone 5)");

    sensor_queue    = xQueueCreate(8, sizeof(sensor_reading_t));
    notify_queue    = xQueueCreate(4, sizeof(notify_event_t));
    net_event_group = xEventGroupCreate();

    wifi_manager_init(net_event_group);

    xTaskCreate(sensor_task,  "sensor_task",  3072, NULL, 5, NULL);
    xTaskCreate(monitor_task, "monitor_task", 3072, NULL, 4, NULL);
    xTaskCreate(notify_task,  "notify_task",  8192, NULL, 3, NULL);
}


