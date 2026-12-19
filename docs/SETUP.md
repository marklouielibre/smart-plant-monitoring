# Configuration and Notification Setup

Never commit `include/secrets.h` to Git. Keep all real Wi-Fi passwords, API tokens, and webhook URLs strictly inside your local copy.

## 1. Create Your Local Secrets File
Copy the template file before building:

    Copy-Item include\secrets.example.h include\secrets.h

## 2. Configure Credentials in `include/secrets.h`
Fill in the placeholders for your local environment:
- **Wi-Fi:** Set `WIFI_SSID` and `WIFI_PASSWORD` to a 2.4 GHz network reachable by the ESP32.
- **Gmail (SMTP over TLS):** Enable 2-Step Verification on your Google Account, generate a 16-character App Password, and enter the sender email, App Password, and recipient address.
- **Telegram:** Create a bot via `@BotFather` to obtain the bot token, then retrieve your target `chat_id` via `getUpdates`.
- **Discord:** Open your server channel settings, navigate to **Integrations -> Webhooks**, create a webhook, and paste the webhook URL.
- **ntfy:** Choose a unique, private topic name on `ntfy.sh` (or your self-hosted ntfy server) and subscribe to that topic in the ntfy mobile or web app.
