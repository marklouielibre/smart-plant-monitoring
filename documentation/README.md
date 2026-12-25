# Smart Plant Monitoring System – Video Documentation

This folder contains the video documentation of my BCA152 Smart Plant Monitoring System Laboratory Project.

## Video Documentation

The video presents my laboratory implementation, including the ESP32 (`esp32dev`) hardware setup with a B10K potentiometer simulating soil moisture on `GPIO 34` (ADC1) and a DHT11 temperature and humidity sensor on `GPIO 4`, ESP-IDF and FreeRTOS firmware built with PlatformIO, modular `wifi_manager`, `monitoring`, and `notifications` components, Wi-Fi auto-reconnect with `WIFI_PS_NONE` and SNTP time synchronization (UTC+8, PST), parallel four-channel alert integrations (Gmail SMTP/TLS, Telegram Bot API, Discord Webhooks, and ntfy) with 1 automatic retry on failure, and features including `portMUX_TYPE` critical-section DHT11 timing, debounced DRY/NORMAL/WET soil state transitions, cooldown handling, environmental delta triggers, and unified emoji-free alert cards.

**Google Drive Link:**

[Watch the Smart Plant Monitoring System Laboratory Video Documentation](https://drive.google.com/drive/folders/1D_N-s1l4VURGQ9tO581WB0YYFDWoCsBH?usp=drive_link)

## Purpose

This documentation serves as a visual record of my laboratory activities, implementation, testing, and demonstration of the Smart Plant Monitoring System.

Developed for academic and laboratory purposes as part of my BCA152 coursework.
