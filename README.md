# Smart Plant Monitoring System (ESP32 / ESP-IDF)

An ESP32-based smart plant monitoring firmware built with ESP-IDF and FreeRTOS. It continuously reads simulated soil moisture (via potentiometer) alongside ambient temperature and humidity (DHT11), evaluates state transitions and environmental deltas, and dispatches unified, plain-text alert cards in parallel across four notification channels.

## Key Features
- **Modular ESP-IDF Architecture:** Separated into `wifi_manager`, `monitoring`, and `notifications` components.
- **Stable Sensor Polling:** Uses FreeRTOS critical sections (`portMUX_TYPE`) for reliable DHT11 bit-banging and ADC sampling for soil moisture.
- **Debounced Alert Engine:** Filters transient spikes using multi-reading state persistence, alert cooldowns, and environmental delta thresholds.
- **Parallel 4-Channel Dispatch:** Sends alerts simultaneously via FreeRTOS tasks to Gmail (SMTP/TLS), Telegram Bot API, Discord Webhooks, and ntfy with 1 automatic retry on failure.
- **Clean, Emoji-Free Output:** Standardized structured alert cards designed for consistent rendering across email, chat, and push clients.
- **Network Reliability:** Automatic Wi-Fi reconnection, SNTP timestamp synchronization (Philippine Standard Time, UTC+8), and disabled Wi-Fi modem power-save (`WIFI_PS_NONE`) to prevent TLS dropouts.

## Build, Flash, and Monitor
Requires PlatformIO CLI or the PlatformIO VS Code extension configured for ESP-IDF (`esp32dev`):

    # Build firmware
    pio run

    # Upload firmware and open serial monitor (115200 baud)
    pio run -t upload -t monitor

## Documentation Index
- [Bill of Materials](docs/BOM.md)
- [Hardware Wiring Guide](docs/WIRING.md)
- [System Architecture](docs/ARCHITECTURE.md)
- [Monitoring States and Alert Rules](docs/ALERTS.md)
- [Configuration and Notification Setup](docs/SETUP.md)
- [Testing and Verification Guide](docs/TESTING.md)
- [Troubleshooting Guide](docs/TROUBLESHOOTING.md)
