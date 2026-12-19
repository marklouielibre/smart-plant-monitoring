# Smart Plant Monitoring System Lab Report

## Title Block and Metadata

| Field | Information |
| --- | --- |
| Project Title | Smart Plant Monitoring System |
| Author | Mark Louie Libre |
| Course / Subject | [Fill In] |
| Instructor | [Fill In] |
| Date | [Fill In] |
| Repository URL | <https://github.com/marklouielibre/smart-plant-monitoring> |

## Abstract

This report documents the design of a Wi-Fi-enabled plant-monitoring prototype built for the ESP32 with ESP-IDF, FreeRTOS, and PlatformIO. A B10K potentiometer supplies a repeatable analog input that represents soil moisture, while a DHT11 provides ambient temperature and relative-humidity readings. The firmware samples these inputs at five-second intervals, classifies soil status into DRY, NORMAL, and WET states, and requires three consecutive readings before confirming a soil-state candidate. Temperature and humidity changes are evaluated against stored baselines and independent cooldown rules. Confirmed events are placed on a queue and delivered by concurrent FreeRTOS workers through Gmail SMTP over TLS, Telegram, Discord, and ntfy. The design also includes Wi-Fi reconnect handling, SNTP time synchronization, and a critical section around the DHT11 microsecond timing window. The source and configuration review identified two limitations relevant to deployment. No automatic per-channel retry is implemented, and the checked-in ESP-TLS configuration skips server certificate verification. Hardware validation was not performed for this report. The report therefore presents a source-grounded design and a verification plan, with placeholders reserved for future serial and notification evidence.

## 1. Introduction and Project Objectives

Plant care depends on environmental conditions that can change between manual inspections. A connected monitor can provide timely measurements and remote alerts, while filtering transient changes to avoid reacting to every short-lived fluctuation. This project demonstrates that workflow on an ESP32 using a local potentiometer as a stand-in for a soil probe and a DHT11 for ambient sensing.

The prototype has the following engineering objectives.

1. Acquire an analog soil-simulation input and DHT11 temperature and humidity readings on a periodic schedule.
2. Classify soil simulation values into DRY, NORMAL, and WET ranges and require consecutive readings before confirming a state.
3. Detect configured environmental changes and apply cooldown rules to reduce repeated alerts.
4. Separate acquisition, decision logic, Wi-Fi management, and notification delivery into source modules and FreeRTOS tasks.
5. Deliver an event card through four notification services without making one channel's send operation run in the same worker as the other channels.
6. Add network reconnection and SNTP-based local timestamps.
7. Keep local credentials out of version control through the example header and Git ignore rules.

The current implementation meets these objectives at the source-structure level. Runtime behavior, sensor accuracy, notification delivery, and timing stability remain to be confirmed on hardware. The source does not currently implement the one automatic notification retry described in the project brief.

## 2. System Requirements and Hardware Design

### 2.1 Functional requirements

| ID | Requirement | Firmware implementation |
| --- | --- | --- |
| F1 | Read soil-simulation ADC and DHT11 measurements periodically. | `sensor_task()` samples every `SAMPLE_PERIOD_MS`, set to 5000 ms in `src/main.c`. |
| F2 | Classify soil readings into three states. | `classify_moisture()` in `components/monitoring/monitoring.c` uses raw ADC boundaries. |
| F3 | Reject brief soil-state excursions. | `monitor_process_reading()` requires `PERSISTENCE_COUNT`, set to 3 consecutive valid readings. |
| F4 | Generate soil-state and environmental events. | The monitoring module creates `notify_event_t` values for initial/state reports and environmental deltas. |
| F5 | Wait for network connectivity before dispatching events. | `notify_task()` waits for `WIFI_CONNECTED_BIT` in the event group. |
| F6 | Send event cards to four configured services. | `notify_dispatch_all()` starts Gmail, Telegram, Discord, and ntfy channel workers. |
| F7 | Provide a local timestamp after time synchronization. | `wifi_manager_get_timestamp()` returns a formatted timestamp or `UNSYNCED`. |

### 2.2 Non-functional requirements and constraints

- The firmware is split into ESP-IDF components and FreeRTOS tasks so acquisition and alert evaluation are decoupled from network requests.
- Wi-Fi is configured for station mode and reconnects after a disconnect. `esp_wifi_set_ps(WIFI_PS_NONE)` disables modem power saving, which favors lower receive latency at the cost of higher power use.
- The DHT11 read's microsecond handshake and data loop use a `portMUX_TYPE` critical section to reduce interrupt-driven timing jitter. No hardware timing or CRC results were collected for this report.
- Credentials are represented by placeholders in `include/secrets.example.h`. Git ignores `include/secrets.h`. The real local credential header was excluded from this review and is absent from this report.
- The checked-in ESP-TLS settings enable insecure mode and skip server-certificate verification. Production use requires correcting this trust configuration before real credentials are used on an untrusted network.
- The notification senders make one attempt per channel in the current source. An automatic retry requirement is not yet implemented.

### 2.3 Bill of materials

| Qty | Component | Specification / notes | Role |
| --- | --- | --- | --- |
| 1 | ESP32 development board | ESP32-WROOM-32 target represented by PlatformIO `esp32dev` | Microcontroller and Wi-Fi/TLS host |
| 1 | Potentiometer | B10K, 10 kOhm linear | Simulated soil-moisture input |
| 1 | DHT11 sensor | Digital temperature and humidity sensor | Ambient sensing |
| 1 | Pull-up resistor | 10 kOhm, optional with a three-pin sensor module | Pulls a bare DHT11 data line high |
| 1 | Breadboard | Half-size or full-size solderless | Prototyping and shared rails |
| 1 set | Jumper wires | Male-to-male and/or male-to-female | Signal and power connections |
| 1 | Micro-USB data cable | Data-capable | Board power, serial connection, and possible firmware upload |

The component list is also maintained in [BOM.md](BOM.md).

### 2.4 Pinout and wiring

| Device / signal | ESP32 connection | Firmware mapping | Notes |
| --- | --- | --- | --- |
| Potentiometer outer terminal | `3V3` | — | Use the 3.3 V rail. |
| Potentiometer wiper | `GPIO 34` | ADC1 channel 6 | Input-only pin configured for 12-bit one-shot conversion with `ADC_ATTEN_DB_12`. |
| Potentiometer other outer terminal | `GND` | — | Share ground with the board and DHT11. |
| DHT11 data | `GPIO 4` | `DHT11_GPIO` | Add a 10 kOhm pull-up to `3V3` for a bare sensor when required. |
| DHT11 supply | `3V3` | — | Sensor power rail. |
| DHT11 ground | `GND` | — | Common ground rail. |

GPIO 34 maps to ADC1 channel 6 in `src/main.c`. The code selects ADC1 while Wi-Fi is active. Espressif's ESP32 ADC guide documents that ADC2 is also used by Wi-Fi, which makes ADC1 a suitable choice for this continuously connected application. The ESP-IDF oneshot driver used here is described in the [ADC Oneshot Mode Driver guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/peripherals/adc/adc_oneshot.html).

```text
USB power and serial
        │
        ▼
┌────────────────── ESP32 development board ──────────────────┐
│  3V3 ───── potentiometer end terminal and DHT11 VCC          │
│  GND ───── potentiometer end terminal and DHT11 GND          │
│  GPIO 34 ◄─ potentiometer wiper                              │
│  GPIO 4  ◄─ DHT11 DATA, with pull-up to 3V3 if needed        │
│  Wi-Fi ──── access point and notification services           │
└──────────────────────────────────────────────────────────────┘
```

The repository's [Wiring Guide](WIRING.md) provides the connection checklist.

## 3. Software Architecture and Firmware Implementation

### 3.1 Module breakdown

| File or component | Responsibility and key symbols |
| --- | --- |
| `src/main.c` | Initializes the ADC and DHT11 GPIO, defines `sensor_task()`, `monitor_task()`, `notify_task()`, and `app_main()`, and owns the sensor and notification queues. `read_soil_adc()` uses `adc_oneshot_read()`. `read_dht11()` performs the DHT11 bit-banged protocol. |
| `components/monitoring/monitoring.h` | Declares `soil_state_t`, `sensor_reading_t`, `notify_event_t`, `monitor_ctx_t`, and the monitoring API. |
| `components/monitoring/monitoring.c` | Implements `adc_to_moisture_pct()`, `classify_moisture()`, `monitor_init()`, and `monitor_process_reading()`, plus the internal `check_env_change()` and `fill_event()` helpers. |
| `components/wifi_manager/wifi_manager.h` | Defines `WIFI_CONNECTED_BIT` and the Wi-Fi manager interface. |
| `components/wifi_manager/wifi_manager.c` | Initializes NVS, the station interface, event handlers, reconnect behavior, SNTP, and timestamp formatting. |
| `components/notifications/notifications.h` | Declares channel senders and `notify_dispatch_all()`. |
| `components/notifications/notifications.c` | Formats notification cards, sends HTTP payloads and SMTP mail, and creates the channel workers in `notify_dispatch_all()`. |
| `include/secrets.example.h` | Provides generic credential placeholders for Wi-Fi, Gmail, Telegram, Discord, and ntfy. |

There is no standalone sensor component in this repository. Sensor acquisition is implemented in `src/main.c`, while the separate monitoring component evaluates the readings.

### 3.2 Sensor acquisition and task pipeline

`app_main()` creates two queues and one event group. `sensor_queue` holds eight `sensor_reading_t` records. `notify_queue` holds four `notify_event_t` records. The event group uses `WIFI_CONNECTED_BIT` to signal an acquired station IP address.

The application tasks are created with these stack sizes and priorities.

| Task | Stack size | Priority | Work |
| --- | ---: | ---: | --- |
| `sensor_task` | 3072 bytes | 5 | Initializes ADC/GPIO, samples every 5000 ms, and sends a `sensor_reading_t` to `sensor_queue`. |
| `monitor_task` | 3072 bytes | 4 | Calls `monitor_process_reading()` and queues confirmed events. |
| `notify_task` | 8192 bytes | 3 | Waits for an event and Wi-Fi connectivity, obtains a formatted timestamp, then calls `notify_dispatch_all()`. |

The DHT11 start pulse pulls the data pin low for 20 ms outside the critical section. The code then enters `portENTER_CRITICAL(&s_dht_mux)` for the response handshake and 40-bit read, using `esp_rom_delay_us()` for short waits. It exits with `portEXIT_CRITICAL(&s_dht_mux)`, checks the checksum, and converts the two integer/fraction byte pairs to floats. When a read fails, `sensor_task()` logs a warning and reuses the last temperature and humidity values. It still marks the queued reading valid because the ADC input remains available.

### 3.3 Soil classification, persistence, and cooldowns

`src/main.c` configures `ADC_UNIT_1`, `ADC_CHANNEL_6`, a 12-bit result, and `ADC_ATTEN_DB_12`. `monitoring.c` uses `ADC_DRY_REF` equal to 0 and `ADC_WET_REF` equal to 4095. `adc_to_moisture_pct()` maps this range to an integer percentage.

| State | Source condition in `classify_moisture()` |
| --- | --- |
| DRY | `raw_adc < 1365` |
| NORMAL | `1365 <= raw_adc <= 2730` |
| WET | `raw_adc > 2730` |

The `monitor_ctx_t` fields `candidate_state` and `consecutive_count` track a candidate. The count resets to one when the classified state changes. `PERSISTENCE_COUNT` is 3, so three consecutive valid readings are required. The first confirmed soil state sends an `Initial status report`. A later transition to NORMAL uses the reason `Recovery to NORMAL`. Other soil transitions are formatted as `Alert: <previous> -> <current>`.

`COOLDOWN_MS` is 15 minutes. The code suppresses a new soil transition when it returns to `last_alert_state` before that cooldown expires. The cooldown compares `sensor_reading_t.timestamp_ms`, a monotonic elapsed-millisecond value derived from `esp_timer_get_time()`.

### 3.4 Environmental delta triggers

The monitoring component stores its environmental baseline in static variables. The first usable DHT11 value establishes the baseline. Readings at or below 0.1 C and 0.1 percent relative humidity together are treated as uninitialized and skipped.

- `TEMP_DELTA_C` is 2.0 C. An absolute temperature difference greater than or equal to that value can trigger an event.
- `RH_DELTA_PCT` is 5.0 percentage points. An absolute relative-humidity difference greater than or equal to that value can trigger an event.
- `ENV_COOLDOWN_MS` is 60,000 ms. The timer starts from the last environmental alert.
- A trigger may be temperature-only, humidity-only, or both. After an accepted environmental event, the current values become the new baseline. Accepted soil state events also update the environmental baseline when either value is usable.

### 3.5 Wi-Fi and timestamp handling

`wifi_manager_init()` initializes NVS, the network interface, default event loop, station interface, and Wi-Fi driver. The event handler reconnects after `WIFI_EVENT_STA_DISCONNECTED`, clears `WIFI_CONNECTED_BIT`, and resets the reconnect counter when an IP address is obtained. On `IP_EVENT_STA_GOT_IP`, it sets the connection bit and starts SNTP polling against `pool.ntp.org`.

The code sets the POSIX timezone string to `PST-8`, which is intended by its comment to represent Philippine Standard Time at UTC+8. `wifi_manager_get_timestamp()` formats the local time as `%Y-%m-%d %H:%M:%S PST`. Before the clock reaches the code's 2024 validity cutoff, it returns `UNSYNCED`. The task does not wait for SNTP synchronization before dispatch, so an early event can retain the `UNSYNCED` label. The application also calls `esp_log_level_set("wifi", ESP_LOG_WARN)` to reduce Wi-Fi driver log volume.

### 3.6 Notification payloads and concurrency

The notification module creates a `notify_task_arg_t` copy of each event and timestamp for each worker. It starts four FreeRTOS tasks without an intentional delay between their creation calls. The task names are `ntfy_tx`, `tg_tx`, `dc_tx`, and `mail_tx`. Their configured stack sizes are 6144 bytes each for ntfy, Telegram, and Discord, and 8192 bytes for Gmail. Each worker has priority 5, calls its channel sender once, signals a counting semaphore, frees its argument, and deletes itself. The dispatcher waits on the semaphore before deleting it. If semaphore creation fails, it calls the four channel senders sequentially.

The common card contains plant ID, status, event reason, moisture percentage and raw ADC value, temperature, humidity, and time. Gmail and ntfy use a multi-line plain-text card. Telegram and Discord use the same data in a JSON string with escaped newline sequences. The state labels are `DRY (Needs Water)`, `WET (Overwatered)`, and `NORMAL (Healthy)`.

The source has no per-channel retry loop or second sender invocation. `notify_worker_task()` also discards the channel sender's returned `esp_err_t`. The sender implementations log request status or SMTP errors, and each sibling worker has its own task. The requested one-retry behavior therefore remains an implementation gap.

The dispatcher comment says it waits a maximum of 15 seconds, but the implementation calls `xSemaphoreTake()` up to four times with a 15-second timeout each. Its total blocking duration can therefore exceed 15 seconds if workers fail to signal completion. This is another point for a future code correction and timed verification.

### 3.7 Credential and transport configuration

`include/secrets.example.h` contains placeholder macros for `WIFI_SSID`, `WIFI_PASSWORD`, Gmail SMTP fields, Telegram values, a Discord webhook URL, and the ntfy topic. The setup guide copies this template to the ignored local path `include/secrets.h`.

The SMTP sender connects to the configured host and port, defaults supplied in the example to Gmail on port 465, and carries SMTP commands over `esp_tls`. Telegram, Discord, and ntfy use HTTPS through `esp_http_client`. Both client configurations set `.crt_bundle_attach = NULL`, and the checked-in `sdkconfig.defaults` enables `CONFIG_ESP_TLS_INSECURE` and `CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY`. The current TLS configuration lacks authenticated server identity verification. Correct it before real credentials or alert data are used over an untrusted network.

## 4. Engineering Challenges and Stability Solutions

### 4.1 DHT11 timing sensitivity

The DHT11 protocol uses pulse-width timing on a single data pin. Wi-Fi and RTOS activity can interrupt software-timed reads. `read_dht11()` uses a `portMUX_TYPE` and `portENTER_CRITICAL()` / `portEXIT_CRITICAL()` around the response and bit-reading window. The initial 20 ms sensor start pulse remains outside that window so the task can delay normally. This is a source-level timing mitigation. CRC and timeout behavior still needs hardware verification under Wi-Fi load.

### 4.2 Network latency and disconnected access points

The Wi-Fi event handler attempts a reconnect whenever the station disconnects. `esp_wifi_set_ps(WIFI_PS_NONE)` disables modem sleep to reduce receive latency, which increases power consumption. These choices may help with network responsiveness, but source inspection alone cannot establish that TLS dropouts have been eliminated. Each notification channel has a separate worker. Automatic retry of failed channel requests is absent from the current source.

### 4.3 Wi-Fi log volume

`app_main()` sets the `wifi` log tag level to `ESP_LOG_WARN`. This filters lower-severity driver messages from the application serial output while preserving warning and error messages.

### 4.4 Credential and TLS security

The `.gitignore` entry for `include/secrets.h` and the placeholder-only `include/secrets.example.h` separate local credentials from the tracked template. This reduces accidental credential commits. The current transport still sends credentials without authenticated server identity. Since the checked-in ESP-TLS settings skip certificate verification, enable and test peer verification before deployment with real credentials.

## 5. Testing Methodology and Verification Plan

### 5.1 Verification matrix

The following tests are planned. Their expected results are derived from source thresholds and control flow. No measured results are asserted here.

| Test | Method | Expected behavior from the source | Evidence |
| --- | --- | --- | --- |
| DRY classification | Set potentiometer output below ADC value 1365 and maintain it for three consecutive samples. | Candidate becomes DRY, and a confirmed event is queued after the third consecutive valid reading. | [Insert Serial Monitor Screenshot Here] |
| NORMAL classification and recovery | Move the wiper to an ADC value from 1365 through 2730, inclusive, and maintain it for three samples. | The confirmed state becomes NORMAL. A transition into NORMAL uses `Recovery to NORMAL` as the reason. | [Insert Serial Monitor Screenshot Here] |
| WET classification | Set potentiometer output above ADC value 2730 and maintain it for three samples. | Candidate becomes WET and is confirmed after three consecutive valid readings. | [Insert Serial Monitor Screenshot Here] |
| Persistence rejection | Move briefly across a threshold for one or two samples, then return to the previous range. | The candidate count resets on a changed classification, so the unconfirmed excursion does not produce a soil transition event. | [Insert Serial Monitor Screenshot Here] |
| Soil cooldown | After an alert for a soil state, transition through another state and return to the last alerted state within 15 minutes, then repeat after cooldown expiry. | A return to `last_alert_state` inside the cooldown is suppressed. A later eligible transition can be reported. | [Insert Serial Monitor Screenshot Here] |
| Temperature delta | Change temperature from the stored baseline by at least 2.0 C, allowing for the 60-second environmental cooldown. | A temperature event is generated when the absolute difference reaches the configured threshold. | [Insert Notification Screenshot Here] |
| Humidity delta | Change relative humidity from the stored baseline by at least 5.0 percentage points, allowing for the cooldown. | A humidity event is generated when the absolute difference reaches the configured threshold. | [Insert Notification Screenshot Here] |
| SNTP timestamp | Connect to a Wi-Fi access point with internet access and inspect a timestamp after SNTP synchronization. | The timestamp is formatted as `YYYY-MM-DD HH:MM:SS PST`. Before the code's time validity cutoff it is `UNSYNCED`. | [Insert Serial Monitor Screenshot Here] |
| Four-channel dispatch | Trigger one confirmed event with all four services configured and reachable. | Four workers are created for the event and each sender is invoked once. | [Insert Gmail, Telegram, Discord, and ntfy Screenshots Here] |
| Single-channel failure isolation | Cause one channel endpoint to reject or time out during a dispatch while keeping the other channels reachable. | The channels run in separate worker tasks, so sibling sends can proceed. The failed sender is called once. | [Insert Notification and Serial Monitor Screenshots Here] |
| Automatic retry requirement | Cause one channel to fail once and then accept a second request. | Current source has no retry path, so this acceptance test is expected to fail until retry logic is implemented. | [Retry test pending implementation] |

For a repeatable software-only verification of threshold boundaries, a future unit-test harness can call `classify_moisture()` with boundary inputs and drive `monitor_process_reading()` with synthetic records. The repository currently has no tracked test cases in `test/`.

### 5.2 Observed outputs and hardware evidence

No connected ESP32, live serial capture, external notification delivery, or physical sensor measurements were available during repository review and document preparation. Insert genuine outputs when the hardware tests are completed.

```text
[Insert Serial Monitor Screenshot Here]
[Insert Gmail Notification Screenshot Here]
[Insert Telegram Notification Screenshot Here]
[Insert Discord Notification Screenshot Here]
[Insert ntfy Notification Screenshot Here]
```

## 6. Version Control and Development Workflow

The visible history shows small commits grouped around implementation milestones and documentation topics. Examples from `git log --oneline` include:

- `2e86eb9 chore: initialize modular ESP-IDF project structure`
- `ff172fb feat: implement FreeRTOS task pipeline with debounce and cooldown`
- `f58fdda docs(testing): add hardware verification checklist and test matrix`
- `ed3b114 feat(app): integrate potentiometer, DHT11 critical-section fix, and Wi-Fi log filter`
- `16e0faf feat(notify): add parallel FreeRTOS dispatch, clean card layout, and retry logic`
- `f4c9e18 docs(readme): add build commands and documentation index`

The `16e0faf` commit subject mentions retry logic, but the current notification source has no retry implementation. The report follows the checked-out code behavior. Documentation is grouped under `docs/`, and the local credential header is excluded from Git by `.gitignore`.

## 7. Conclusion and Future Recommendations

The project provides a modular firmware path from periodic sensor acquisition through filtered alert evaluation to four concurrent notification channels. Its thresholds, debounce count, cooldowns, pin mappings, task setup, reconnect handler, and timestamp behavior are explicit in source code. This report describes those implementation details and provides test procedures. No unmeasured outcomes are presented as results.

Recommended next steps are to add and verify a per-channel retry policy, enable server certificate verification, correct the dispatcher completion timeout to match its intended limit, and run the verification matrix on a physical board. Further system improvements could replace the potentiometer with a calibrated capacitive soil-moisture sensor, add a properly protected relay and water-pump actuator, evaluate deep-sleep operation for battery use, expose readings through MQTT or a web dashboard, and add authenticated OTA updates.

## 8. References

1. Espressif Systems, [ESP-IDF Programming Guide for ESP32](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/).
2. Espressif Systems, [ADC Oneshot Mode Driver](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/peripherals/adc/adc_oneshot.html).
3. Espressif Systems, [Wi-Fi Driver Guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/network/esp_wifi.html).
4. Espressif Systems, [System Time and SNTP](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/system_time.html).
5. FreeRTOS, [Event Groups](https://www.freertos.org/Documentation/02-Kernel/02-Kernel-features/06-Event-groups) and [`xEventGroupWaitBits()` API](https://developer.freertos.org/Documentation/02-Kernel/04-API-references/12-Event-groups-or-flags/04-xEventGroupWaitBits).
6. AOSONG, [DHT11 Product Manual](https://download.kamami.pl/p1180541-Dokumentacja-DHT11.pdf).
7. PlatformIO, [Espressif 32 Platform documentation](https://docs.platformio.org/page/platforms/espressif32.html).
8. Telegram, [Bot API: `sendMessage`](https://core.telegram.org/bots/api#sendmessage).
9. Discord, [Webhook Resource and Execute Webhook](https://github.com/discord/discord-api-docs/blob/main/developers/resources/webhook.mdx).
10. ntfy, [Publishing messages](https://docs.ntfy.sh/publish/).
11. IETF, [RFC 8314: Use of TLS for Email Submission and Access](https://datatracker.ietf.org/doc/html/rfc8314).
12. Google Account Help, [Sign in with app passwords](https://support.google.com/mail/answer/185833).
