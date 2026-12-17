#include "notifications.h"
#include "secrets.h"
#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"

static const char *TAG = "NOTIFY";

static void format_message_text(const notify_event_t *event, const char *timestamp,
                                char *out_buf, size_t buf_len)
{
    snprintf(out_buf, buf_len,
             "[%s] %s | Soil: %s (%d%%, ADC=%d) | Temp: %.1f C | RH: %.1f%% | Time: %s",
             event->plant_id,
             event->reason,
             soil_state_to_str(event->new_state),
             event->moisture_pct,
             event->raw_adc,
             event->temperature_c,
             event->humidity_pct,
             timestamp);
}

static esp_err_t http_post_json(const char *url, const char *auth_header,
                                const char *json_payload, const char *channel_name)
{
    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 10000,
        .crt_bundle_attach = esp_crt_bundle_attach, // TLS verification enabled
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        ESP_LOGE(TAG, "[%s] Failed to init HTTP client", channel_name);
        return ESP_FAIL;
    }

    esp_http_client_set_header(client, "Content-Type", "application/json");
    if (auth_header != NULL && auth_header[0] != '\0') {
        esp_http_client_set_header(client, "Authorization", auth_header);
    }
    esp_http_client_set_post_field(client, json_payload, (int)strlen(json_payload));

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

esp_err_t notify_send_telegram(const notify_event_t *event, const char *timestamp)
{
    char url[256];
    char msg[256];
    char payload[512];

    format_message_text(event, timestamp, msg, sizeof(msg));
    snprintf(url, sizeof(url),
             "https://api.telegram.org/bot%s/sendMessage", TELEGRAM_BOT_TOKEN);
    snprintf(payload, sizeof(payload),
             "{\"chat_id\":\"%s\",\"text\":\"%s\"}",
             TELEGRAM_CHAT_ID, msg);

    return http_post_json(url, NULL, payload, "TELEGRAM");
}

esp_err_t notify_send_whatsapp(const notify_event_t *event, const char *timestamp)
{
    char url[256];
    char auth[512];
    char msg[256];
    char payload[640];

    format_message_text(event, timestamp, msg, sizeof(msg));
    snprintf(url, sizeof(url),
             "https://graph.facebook.com/v21.0/%s/messages", WHATSAPP_PHONE_NUMBER_ID);
    snprintf(auth, sizeof(auth), "Bearer %s", WHATSAPP_ACCESS_TOKEN);
    snprintf(payload, sizeof(payload),
             "{\"messaging_product\":\"whatsapp\",\"to\":\"%s\",\"type\":\"text\","
             "\"text\":{\"body\":\"%s\"}}",
             WHATSAPP_RECIPIENT_NUMBER, msg);

    return http_post_json(url, auth, payload, "WHATSAPP");
}

esp_err_t notify_send_x(const notify_event_t *event, const char *timestamp)
{
    char auth[512];
    char msg[256];
    char payload[384];

    format_message_text(event, timestamp, msg, sizeof(msg));
    snprintf(auth, sizeof(auth), "Bearer %s", X_ACCESS_TOKEN);
    snprintf(payload, sizeof(payload), "{\"text\":\"%s\"}", msg);

    return http_post_json(X_API_ENDPOINT, auth, payload, "X");
}

esp_err_t notify_send_gmail(const notify_event_t *event, const char *timestamp)
{
    // Note: Full SMTPS (port 465) handshake with mbedTLS will be wired here
    // once Gmail App Password credentials are configured in include/secrets.h.
    char msg[256];
    format_message_text(event, timestamp, msg, sizeof(msg));
    ESP_LOGI(TAG, "[GMAIL] Prepared SMTP payload for %s via %s:%s -> %s",
             SMTP_RECIPIENT, SMTP_HOST, SMTP_PORT, msg);
    return ESP_OK;
}

void notify_dispatch_all(const notify_event_t *event, const char *timestamp)
{
    notify_send_gmail(event, timestamp);
    notify_send_telegram(event, timestamp);
    notify_send_whatsapp(event, timestamp);
    notify_send_x(event, timestamp);
}
