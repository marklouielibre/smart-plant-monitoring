# Troubleshooting Guide

## DHT11 CRC or Timeout Warnings
- **Cause:** Wi-Fi and FreeRTOS interrupts can preempt the microsecond-level bit-banging loop required by the DHT11 protocol.
- **Fix:** Wrap the DHT11 read window in a FreeRTOS critical section (`portENTER_CRITICAL` / `portEXIT_CRITICAL` with `portMUX_TYPE`) and confirm `GPIO 4` has a stable connection and pull-up resistor if using a bare 4-pin sensor.

## Intermittent TLS Handshake or Wi-Fi Dropouts
- **Cause:** ESP32 default Wi-Fi modem power-save mode can introduce latency spikes during concurrent TLS connections to Gmail, Telegram, Discord, and ntfy.
- **Fix:** Call `esp_wifi_set_ps(WIFI_PS_NONE)` right after `esp_wifi_start()` in `wifi_manager_init()`.

## Noisy Wi-Fi Driver Logs in Serial Monitor
- **Cause:** Default ESP-IDF logging prints verbose `ADDBA`/`DELBA` block-ack frames under heavy traffic.
- **Fix:** Set `esp_log_level_set("wifi", ESP_LOG_WARN);` during application startup.

## Flashing Fails to Connect to ESP32
- **Cause:** Some ESP32 dev boards do not auto-reset into bootloader mode on Windows USB-UART drivers.
- **Fix:** Hold the **BOOT** button while `Connecting...` appears in PlatformIO, then release it once upload percentage starts progressing.
