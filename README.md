# Smart Plant Monitoring System

## Technical abstract

This repository contains an ESP32 plant-monitoring prototype built with ESP-IDF through PlatformIO and organized around FreeRTOS tasks. A potentiometer on GPIO 34 simulates soil moisture, while a DHT11 on GPIO 4 provides ambient temperature and relative humidity. The firmware samples every five seconds, filters soil-state changes across consecutive readings, applies soil and environmental alert rules, and dispatches plain-text notifications through Gmail over SMTP/TLS, Telegram, Discord, and ntfy. Wi-Fi reconnect handling and SNTP-based UTC+8 timestamps are provided by a separate component.

## Features

- Modular ESP-IDF components for monitoring, Wi-Fi management, and notifications.
- ADC1 one-shot sampling on GPIO 34 and DHT11 bit-banging on GPIO 4. The DHT11 handshake and 40-bit read are placed inside a FreeRTOS critical section using `portMUX_TYPE`.
- Five-second sensor sampling, three-reading soil-state persistence, an initial status report, and soil alert cooldown handling.
- Environmental alerts on temperature changes of at least 2.0 C or relative-humidity changes of at least 5.0 percentage points, with a one-minute environmental cooldown.
- Four concurrent FreeRTOS notification workers for Gmail SMTP over TLS, Telegram, Discord, and ntfy.
- Wi-Fi reconnect handling, SNTP using `pool.ntp.org`, UTC+8 local time formatting, and `WIFI_PS_NONE` to disable Wi-Fi modem power saving.
- Wi-Fi driver log filtering at `ESP_LOG_WARN`.

The current notification source invokes each channel once per event. It does not implement the one automatic retry described in the project brief. Retry behavior is recorded as a known implementation gap in the lab report.

## Repository layout

This tree shows the tracked application, build, and documentation files. Generated PlatformIO output and local ignored files are excluded.

```text
.
├── CMakeLists.txt
├── LICENSE
├── README.md
├── config.example
├── platformio.ini
├── sdkconfig.defaults
├── sdkconfig.esp32dev
├── components
│   ├── monitoring
│   │   ├── CMakeLists.txt
│   │   ├── monitoring.c
│   │   └── monitoring.h
│   ├── notifications
│   │   ├── CMakeLists.txt
│   │   ├── notifications.c
│   │   └── notifications.h
│   └── wifi_manager
│       ├── CMakeLists.txt
│       ├── wifi_manager.c
│       └── wifi_manager.h
├── docs
│   ├── ALERTS.md
│   ├── ARCHITECTURE.md
│   ├── BOM.md
│   ├── LAB_REPORT.md
│   ├── SETUP.md
│   ├── TESTING.md
│   ├── TROUBLESHOOTING.md
│   └── WIRING.md
├── include
│   └── secrets.example.h
└── src
    ├── CMakeLists.txt
    └── main.c
```

## Hardware summary

| Item | Connection or configuration | Purpose |
| --- | --- | --- |
| ESP32 development board | PlatformIO board target `esp32dev` | Runs the ESP-IDF firmware and Wi-Fi client |
| B10K potentiometer | Outer pins to `3V3` and `GND`, wiper to `GPIO 34` / ADC1 channel 6 | Simulates an analog soil-moisture input |
| DHT11 | Data to `GPIO 4`, power to `3V3`, ground to `GND` | Measures ambient temperature and humidity |
| Shared power rails | `3V3` and common `GND` | Keep sensor signals within the ESP32 logic range |
| DHT11 pull-up | 10 kOhm from data to `3V3` for a bare four-pin sensor, if needed | Holds the data line high |

See the [Bill of Materials](docs/BOM.md) and [Wiring Guide](docs/WIRING.md) for the component list and connection details.

## Architecture and data flow

```text
sensor_task in src/main.c
  ├─ ADC1 read: GPIO 34 potentiometer
  └─ DHT11 read: GPIO 4, microsecond timing protected by portMUX_TYPE
          │ sensor_reading_t, every 5 seconds
          ▼
sensor_queue (8 entries)
          ▼
monitor_task in src/main.c
  └─ monitor_process_reading() in components/monitoring/
       ├─ classify soil state and apply persistence/cooldowns
       └─ evaluate temperature and humidity deltas
          │ notify_event_t
          ▼
notify_queue (4 entries)
          ▼
notify_task waits for WIFI_CONNECTED_BIT
          │
          ▼
notify_dispatch_all() in components/notifications/
          ├─ Gmail SMTP/TLS worker
          ├─ Telegram HTTP worker
          ├─ Discord webhook HTTP worker
          └─ ntfy HTTP worker

wifi_manager component ── Wi-Fi reconnect, connection event, and SNTP time
```

The three application tasks are created in `app_main()`. The notification dispatcher creates four channel workers for an event and waits on a counting semaphore for worker completion. The code currently has no automatic retry for a failed channel request.

## Monitoring rules

Soil classification uses the raw 12-bit ADC reading from 0 through 4095.

| State | Exact condition |
| --- | --- |
| DRY | ADC reading below 1365 |
| NORMAL | ADC reading from 1365 through 2730, inclusive |
| WET | ADC reading above 2730 |

The first confirmed soil state generates an initial status report. A candidate soil state must appear in three consecutive valid readings before it is confirmed. Readings are sampled every five seconds. The soil alert cooldown is 15 minutes when a new transition returns to the most recently alerted soil state. Environmental alerts use a separate one-minute cooldown. Temperature and humidity changes are compared with the last reported baseline. Either an absolute temperature change of at least 2.0 C or an absolute relative-humidity change of at least 5.0 percentage points can trigger an environmental event. Accepted soil alerts also update the environmental baseline.

`adc_to_moisture_pct()` maps the 0–4095 range to an integer 0–100 percentage using integer arithmetic. The reported percentage is normalized from the potentiometer simulation and has not been calibrated against a physical soil probe.

## Notification card

Gmail and ntfy use the following plain-text fields. Telegram and Discord use the same card content in JSON payloads, prefixed by `Smart Plant Monitor [PLANT-01]`.

```text
Plant ID : PLANT-01
Status   : DRY (Needs Water)
Event    : [event reason]
---------------------------
Moisture : [moisture percent]% (ADC: [raw ADC reading])
Temp     : [temperature] C
Humidity : [relative humidity]%
Time     : [YYYY-MM-DD HH:MM:SS PST or UNSYNCED]
```

The card layout is based on `format_plain_report()` and `format_json_card()` in `components/notifications/notifications.c`. `PLANT-01` and the status wording are defined in the firmware. Bracketed values are placeholders because no test readings were collected.

## Setup and build

1. Install PlatformIO Core or the PlatformIO IDE with the ESP-IDF framework support.
2. Copy the credential template to a local header.

   ```powershell
   Copy-Item include\secrets.example.h include\secrets.h
   ```

3. Replace the example values in `include/secrets.h` with the Wi-Fi SSID and password and the credentials for any notification channels you plan to use. The local header is ignored by Git. Do not commit it.
4. Build the firmware.

   ```sh
   pio run
   ```

5. With an ESP32 connected and configured for the correct upload port, upload the firmware and open the serial monitor at 115200 baud.

   ```sh
   pio run -t upload -t monitor
   ```

The upload command is documented for a future hardware run. No firmware upload or live hardware test was performed while preparing this documentation.

### Transport security note

Although the notification code opens TLS connections, `sdkconfig.defaults` enables `CONFIG_ESP_TLS_INSECURE` and `CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY`, while the SMTP and HTTP client configurations do not attach a certificate bundle. Server certificate identity remains unverified in the checked-in configuration. Treat this as a prototype configuration and correct certificate verification before using real credentials on an untrusted network.

## Documentation

- [Bill of Materials](docs/BOM.md)
- [Hardware Wiring Guide](docs/WIRING.md)
- [System Architecture](docs/ARCHITECTURE.md)
- [Monitoring States and Alert Rules](docs/ALERTS.md)
- [Configuration and Notification Setup](docs/SETUP.md)
- [Testing and Verification Guide](docs/TESTING.md)
- [Troubleshooting Guide](docs/TROUBLESHOOTING.md)
- [Lab Report](docs/LAB_REPORT.md)

## License

This project is provided under the [MIT License](LICENSE).
