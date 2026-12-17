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

// Meta WhatsApp Cloud API
#define WHATSAPP_ACCESS_TOKEN       "YOUR_META_ACCESS_TOKEN"
#define WHATSAPP_PHONE_NUMBER_ID    "YOUR_PHONE_NUMBER_ID"
#define WHATSAPP_RECIPIENT_NUMBER   "639XXXXXXXXX"

// X (formerly Twitter) API v2 (OAuth 2.0 Bearer/User Token or approved relay)
#define X_API_ENDPOINT              "https://api.x.com/2/tweets"
#define X_ACCESS_TOKEN              "YOUR_X_USER_ACCESS_TOKEN"

#endif // SECRETS_H
