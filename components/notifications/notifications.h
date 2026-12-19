#ifndef NOTIFICATIONS_H
#define NOTIFICATIONS_H

#include "esp_err.h"
#include "monitoring.h"

esp_err_t notify_send_telegram(const notify_event_t *event, const char *timestamp);
esp_err_t notify_send_discord(const notify_event_t *event, const char *timestamp);
esp_err_t notify_send_ntfy(const notify_event_t *event, const char *timestamp);
esp_err_t notify_send_gmail(const notify_event_t *event, const char *timestamp);

// Dispatches to all 4 required channels and logs each result
void notify_dispatch_all(const notify_event_t *event, const char *timestamp);

#endif // NOTIFICATIONS_H
