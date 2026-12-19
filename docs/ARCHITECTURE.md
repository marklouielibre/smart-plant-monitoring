# System Architecture

## Component Layout
- `src/main.c`: Hardware driver setup (ADC1 on `GPIO 34`, DHT11 bit-banging on `GPIO 4`), FreeRTOS initialization, and Wi-Fi log level filtering.
- `components/wifi_manager/`: Station-mode Wi-Fi setup, automatic reconnect via FreeRTOS Event Group, SNTP synchronization (`pool.ntp.org`, `PST-8`), and `WIFI_PS_NONE` configuration.
- `components/monitoring/`: Periodic sensor sampling, soil state classification, debounce/persistence filtering, cooldown tracking, and delta evaluation.
- `components/notifications/`: Unified emoji-free card formatting and parallel FreeRTOS worker tasks for Gmail, Telegram, Discord, and ntfy.

## Runtime Data Flow
1. **Wi-Fi and Time Sync:** `wifi_manager` connects to the configured AP, disables modem power-save mode, sets `WIFI_CONNECTED_BIT`, and starts SNTP polling.
2. **Sensor Acquisition:** `main` / `monitoring` samples soil moisture via ADC (`GPIO 34`) and reads temperature/humidity from the DHT11 (`GPIO 4`) inside a FreeRTOS critical section (`portMUX_TYPE`) to prevent interrupt jitter from corrupting microsecond timings.
3. **Alert Decision:** Each reading is compared against soil state boundaries, persistence counters, cooldown timers, and environmental delta thresholds.
4. **Parallel Dispatch:** When an alert triggers, `notifications` spawns dedicated FreeRTOS tasks for Gmail, Telegram, Discord, and ntfy so slow network responses on one service do not block the other three. The current source invokes each channel sender once and does not implement an automatic retry. A retry is a known implementation gap.
