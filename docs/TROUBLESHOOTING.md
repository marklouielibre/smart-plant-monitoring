# Troubleshooting Guide

## DHT11 CRC or Timeout Warnings
- **Cause:** Wi-Fi and FreeRTOS interrupts can preempt the microsecond-level bit-banging loop required by the DHT11 protocol.
- **Fix:** Wrap the DHT11 read window in a FreeRTOS critical section (`portENTER_CRITICAL` / `portEXIT_CRITICAL` with `portMUX_TYPE`) and confirm `GPIO 4` has a stable connection and pull-up resistor if using a bare 4-pin sensor.

## Intermittent TLS Handshake or Wi-Fi Dropouts
- **Possible cause** ESP32 Wi-Fi modem power-save mode can increase packet receive latency during network requests.
- **Current mitigation** `wifi_manager_init()` calls `esp_wifi_set_ps(WIFI_PS_NONE)` after `esp_wifi_start()`. This disables modem sleep and increases power use, though it does not guarantee that all TLS or Wi-Fi failures are eliminated.
- **Retry status** The current notification sender code makes one request per channel and has no automatic retry path.
- **TLS verification warning** The checked-in ESP-TLS configuration skips server certificate verification. Enable and verify certificate checking before using real credentials on an untrusted network.

## Noisy Wi-Fi Driver Logs in Serial Monitor
- **Cause:** Default ESP-IDF logging prints verbose `ADDBA`/`DELBA` block-ack frames under heavy traffic.
- **Fix:** Set `esp_log_level_set("wifi", ESP_LOG_WARN);` during application startup.

## Flashing Fails to Connect to ESP32
- **Cause:** Some ESP32 dev boards do not auto-reset into bootloader mode on Windows USB-UART drivers.
- **Fix:** Hold the **BOOT** button while `Connecting...` appears in PlatformIO, then release it once upload percentage starts progressing.
