#include "notifications.h"
#include "secrets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_tls.h"
#include "mbedtls/base64.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

static const char *TAG = "NOTIFY";

/* ---------- Formatting Helpers ---------- */

static const char *get_state_badge(soil_state_t state)
{
    switch (state) {
        case SOIL_STATE_DRY:    return "DRY (Needs Water)";
        case SOIL_STATE_WET:    return "WET (Overwatered)";
        case SOIL_STATE_NORMAL: return "NORMAL (Healthy)";
        default:          return "? UNKNOWN";
    }
}

static const char *get_ntfy_priority(soil_state_t state)
{
    return (state == SOIL_STATE_NORMAL) ? "default" : "high";
}

/* Multi-line plain text (used for Gmail and ntfy) */
static void format_plain_report(const notify_event_t *event, const char *timestamp,
                                char *out_buf, size_t buf_len)
{
    snprintf(out_buf, buf_len,
             "Plant ID : %s\n"
             "Status   : %s\n"
             "Event    : %s\n"
             "---------------------------\n"
             "Moisture : %d%% (ADC: %d)\n"
             "Temp     : %.1f C\n"
             "Humidity : %.1f%%\n"
             "Time     : %s",
             event->plant_id,
             get_state_badge(event->new_state),
             event->reason,
             event->moisture_pct,
             event->raw_adc,
             event->temperature_c,
             event->humidity_pct,
             timestamp);
}

/* JSON-escaped multi-line message (used for Telegram and Discord) */
static void format_json_card(const notify_event_t *event, const char *timestamp,
                             char *out_buf, size_t buf_len)
{
    snprintf(out_buf, buf_len,
             "Smart Plant Monitor [%s]\\n"
             "Status   : %s\\n"
             "Event    : %s\\n"
             "---------------------------\\n"
             "Moisture : %d%% (ADC: %d)\\n"
             "Temp     : %.1f C\\n"
             "Humidity : %.1f%%\\n"
             "Time     : %s",
             event->plant_id,
             get_state_badge(event->new_state),
             event->reason,
             event->moisture_pct,
             event->raw_adc,
             event->temperature_c,
             event->humidity_pct,
             timestamp);
}

/* ---------- HTTP Helper ---------- */

static esp_err_t http_post_data(const char *url, const char *content_type,
                                const char *body, const char *channel_name,
                                const char *extra_title, const char *extra_priority)
{
    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 8000,
        .crt_bundle_attach = NULL,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        ESP_LOGE(TAG, "[%s] Failed to init HTTP client", channel_name);
        return ESP_FAIL;
    }

    esp_http_client_set_header(client, "Content-Type", content_type);
    if (extra_title) {
        esp_http_client_set_header(client, "Title", extra_title);
    }
    if (extra_priority) {
        esp_http_client_set_header(client, "Priority", extra_priority);
    }

    esp_http_client_set_post_field(client, body, (int)strlen(body));

    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        int status = esp_http_client_get_status_code(client);
        ESP_LOGI(TAG, "[%s] HTTP status = %d", channel_name, status);
        if (status < 200 || status >= 300) {
            err = ESP_FAIL;
        }
    } else {
        ESP_LOGE(TAG, "[%s] Request failed: %s", channel_name, esp_err_to_name(err));
    }

    esp_http_client_cleanup(client);
    return err;
}

/* ---------- Channel Senders ---------- */

esp_err_t notify_send_telegram(const notify_event_t *event, const char *timestamp)
{
    char url[256];
    char msg[512];
    char payload[768];

    format_json_card(event, timestamp, msg, sizeof(msg));
    snprintf(url, sizeof(url),
             "https://api.telegram.org/bot%s/sendMessage", TELEGRAM_BOT_TOKEN);
    snprintf(payload, sizeof(payload),
             "{\"chat_id\":\"%s\",\"text\":\"%s\"}",
             TELEGRAM_CHAT_ID, msg);

    return http_post_data(url, "application/json", payload, "TELEGRAM", NULL, NULL);
}

esp_err_t notify_send_discord(const notify_event_t *event, const char *timestamp)
{
    char msg[512];
    char payload[768];

    format_json_card(event, timestamp, msg, sizeof(msg));
    snprintf(payload, sizeof(payload), "{\"content\":\"%s\"}", msg);

    return http_post_data(DISCORD_WEBHOOK_URL, "application/json", payload, "DISCORD", NULL, NULL);
}

esp_err_t notify_send_ntfy(const notify_event_t *event, const char *timestamp)
{
    char url[256];
    char title[96];
    char msg[512];

    snprintf(title, sizeof(title), "[%s] Plant Alert: %s",
             event->plant_id, soil_state_to_str(event->new_state));
    format_plain_report(event, timestamp, msg, sizeof(msg));
    snprintf(url, sizeof(url), "https://ntfy.sh/%s", NTFY_TOPIC);

    return http_post_data(url, "text/plain", msg, "NTFY",
                          title, get_ntfy_priority(event->new_state));
}

/* ---------- SMTPS (Port 465) Helpers for Gmail ---------- */

static int smtp_read_response(esp_tls_t *tls, char *buf, size_t buf_len)
{
    memset(buf, 0, buf_len);
    int len = esp_tls_conn_read(tls, buf, buf_len - 1);
    if (len > 0) {
        buf[len] = '\0';
        ESP_LOGD(TAG, "[GMAIL] S: %s", buf);
    }
    return len;
}

static esp_err_t smtp_send_cmd(esp_tls_t *tls, const char *cmd, char *resp, size_t resp_len, int expected_code)
{
    if (cmd && strlen(cmd) > 0) {
        ESP_LOGD(TAG, "[GMAIL] C: %s", cmd);
        int written = esp_tls_conn_write(tls, cmd, strlen(cmd));
        if (written < 0) {
            ESP_LOGE(TAG, "[GMAIL] Failed to write command");
            return ESP_FAIL;
        }
    }

    int len = smtp_read_response(tls, resp, resp_len);
    if (len <= 0) {
        ESP_LOGE(TAG, "[GMAIL] Empty or failed response from server");
        return ESP_FAIL;
    }

    int code = atoi(resp);
    if (expected_code > 0 && code != expected_code) {
        ESP_LOGE(TAG, "[GMAIL] Unexpected SMTP code %d (expected %d): %s", code, expected_code, resp);
        return ESP_FAIL;
    }
    return ESP_OK;
}

static esp_err_t smtp_send_base64(esp_tls_t *tls, const char *input, char *resp, size_t resp_len, int expected_code)
{
    unsigned char b64[256];
    size_t out_len = 0;
    if (mbedtls_base64_encode(b64, sizeof(b64), &out_len,
                              (const unsigned char *)input, strlen(input)) != 0) {
        ESP_LOGE(TAG, "[GMAIL] Base64 encode failed");
        return ESP_FAIL;
    }

    char line[300];
    snprintf(line, sizeof(line), "%s\r\n", (char *)b64);
    return smtp_send_cmd(tls, line, resp, resp_len, expected_code);
}

esp_err_t notify_send_gmail(const notify_event_t *event, const char *timestamp)
{
    char msg[512];
    char resp[512];
    char cmd[896];
    esp_err_t err = ESP_FAIL;

    format_plain_report(event, timestamp, msg, sizeof(msg));

    esp_tls_cfg_t cfg = {
        .crt_bundle_attach = NULL,
        .timeout_ms = 8000,
    };

    esp_tls_t *tls = esp_tls_init();
    if (!tls) {
        ESP_LOGE(TAG, "[GMAIL] Failed to allocate esp_tls");
        return ESP_FAIL;
    }

    int port = atoi(SMTP_PORT);
    ESP_LOGI(TAG, "[GMAIL] Connecting to %s:%d...", SMTP_HOST, port);
    if (esp_tls_conn_new_sync(SMTP_HOST, strlen(SMTP_HOST), port, &cfg, tls) != 1) {
        ESP_LOGE(TAG, "[GMAIL] TLS connection failed");
        goto cleanup;
    }

    if (smtp_send_cmd(tls, "", resp, sizeof(resp), 220) != ESP_OK) goto cleanup;
    if (smtp_send_cmd(tls, "EHLO esp32.local\r\n", resp, sizeof(resp), 250) != ESP_OK) goto cleanup;
    if (smtp_send_cmd(tls, "AUTH LOGIN\r\n", resp, sizeof(resp), 334) != ESP_OK) goto cleanup;
    if (smtp_send_base64(tls, SMTP_USER, resp, sizeof(resp), 334) != ESP_OK) goto cleanup;
    if (smtp_send_base64(tls, SMTP_APP_PASSWORD, resp, sizeof(resp), 235) != ESP_OK) goto cleanup;

    snprintf(cmd, sizeof(cmd), "MAIL FROM:<%s>\r\n", SMTP_USER);
    if (smtp_send_cmd(tls, cmd, resp, sizeof(resp), 250) != ESP_OK) goto cleanup;

    snprintf(cmd, sizeof(cmd), "RCPT TO:<%s>\r\n", SMTP_RECIPIENT);
    if (smtp_send_cmd(tls, cmd, resp, sizeof(resp), 250) != ESP_OK) goto cleanup;

    if (smtp_send_cmd(tls, "DATA\r\n", resp, sizeof(resp), 354) != ESP_OK) goto cleanup;

    snprintf(cmd, sizeof(cmd),
             "From: Smart Plant Monitor <%s>\r\n"
             "To: <%s>\r\n"
             "Subject: [%s] Plant Alert - %s\r\n"
             "Content-Type: text/plain; charset=UTF-8\r\n"
             "\r\n"
             "%s\r\n"
             ".\r\n",
             SMTP_USER, SMTP_RECIPIENT,
             event->plant_id, soil_state_to_str(event->new_state),
             msg);

    if (smtp_send_cmd(tls, cmd, resp, sizeof(resp), 250) != ESP_OK) goto cleanup;

    smtp_send_cmd(tls, "QUIT\r\n", resp, sizeof(resp), 221);
    ESP_LOGI(TAG, "[GMAIL] Email sent successfully to %s", SMTP_RECIPIENT);
    err = ESP_OK;

cleanup:
    esp_tls_conn_destroy(tls);
    return err;
}

/* ---------- Parallel Dispatcher ---------- */

typedef struct {
    notify_event_t event;
    char timestamp[64];
    SemaphoreHandle_t done_sem;
    esp_err_t (*send_fn)(const notify_event_t *, const char *);
} notify_task_arg_t;

static void notify_worker_task(void *arg)
{
    notify_task_arg_t *t = (notify_task_arg_t *)arg;
    t->send_fn(&t->event, t->timestamp);
    if (t->done_sem) {
        xSemaphoreGive(t->done_sem);
    }
    free(t);
    vTaskDelete(NULL);
}

static void spawn_channel_task(const notify_event_t *event, const char *timestamp,
                               SemaphoreHandle_t done_sem,
                               esp_err_t (*send_fn)(const notify_event_t *, const char *),
                               const char *task_name, uint32_t stack_size)
{
    notify_task_arg_t *arg = (notify_task_arg_t *)malloc(sizeof(notify_task_arg_t));
    if (!arg) {
        ESP_LOGE(TAG, "[%s] Out of memory for task arg", task_name);
        xSemaphoreGive(done_sem);
        return;
    }
    arg->event = *event;
    snprintf(arg->timestamp, sizeof(arg->timestamp), "%s", timestamp ? timestamp : "UNSYNCED");
    arg->done_sem = done_sem;
    arg->send_fn = send_fn;

    BaseType_t ok = xTaskCreate(notify_worker_task, task_name, stack_size, arg, 5, NULL);
    if (ok != pdPASS) {
        ESP_LOGE(TAG, "[%s] Failed to create task", task_name);
        free(arg);
        xSemaphoreGive(done_sem);
    }
}

void notify_dispatch_all(const notify_event_t *event, const char *timestamp)
{
    ESP_LOGI(TAG, "========== PARALLEL DISPATCH START (%s) ==========", soil_state_to_str(event->new_state));

    SemaphoreHandle_t done_sem = xSemaphoreCreateCounting(4, 0);
    if (!done_sem) {
        ESP_LOGE(TAG, "Failed to create counting semaphore; falling back to sequential");
        notify_send_gmail(event, timestamp);
        notify_send_telegram(event, timestamp);
        notify_send_discord(event, timestamp);
        notify_send_ntfy(event, timestamp);
        return;
    }

    // Spawn all 4 channels at the exact same time (no delay between them)
    spawn_channel_task(event, timestamp, done_sem, notify_send_ntfy,     "ntfy_tx",  6144);
    spawn_channel_task(event, timestamp, done_sem, notify_send_telegram, "tg_tx",    6144);
    spawn_channel_task(event, timestamp, done_sem, notify_send_discord,  "dc_tx",    6144);
    spawn_channel_task(event, timestamp, done_sem, notify_send_gmail,    "mail_tx",  8192);

    // Wait for all 4 tasks to finish (max 15s) before cleaning up
    for (int i = 0; i < 4; i++) {
        xSemaphoreTake(done_sem, pdMS_TO_TICKS(15000));
    }
    vSemaphoreDelete(done_sem);

    ESP_LOGI(TAG, "=========== PARALLEL DISPATCH END ============");
}

