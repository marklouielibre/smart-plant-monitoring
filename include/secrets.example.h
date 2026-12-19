#ifndef SECRETS_H
#define SECRETS_H

// Wi-Fi
#define WIFI_SSID                   "YOUR_WIFI_SSID"
#define WIFI_PASSWORD               "YOUR_WIFI_PASSWORD"

// Gmail (SMTP over TLS - port 465 with App Password)
#define SMTP_HOST                   "smtp.gmail.com"
#define SMTP_PORT                   "465"
#define SMTP_USER                   "your_test_email@gmail.com"
#define SMTP_APP_PASSWORD           "YOUR_16_CHAR_APP_PASSWORD"
#define SMTP_RECIPIENT              "recipient_email@gmail.com"

// Telegram Bot API
#define TELEGRAM_BOT_TOKEN          "YOUR_BOT_TOKEN"
#define TELEGRAM_CHAT_ID            "YOUR_CHAT_ID"

// Discord Webhook (free, no bot required)
#define DISCORD_WEBHOOK_URL         "https://discord.com/api/webhooks/YOUR_ID/YOUR_TOKEN"

// ntfy Push Notifications (free, pick a hard-to-guess topic name)
#define NTFY_TOPIC                  "bca152-plant-youruniqueid"

#endif // SECRETS_H
