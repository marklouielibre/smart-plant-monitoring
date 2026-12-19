# Hardware Wiring Guide

Always disconnect USB power from the ESP32 before modifying any breadboard connections.

## Pinout Mapping

| Component | Component Pin | ESP32 Pin | Notes |
| :--- | :--- | :--- | :--- |
| **Potentiometer (Soil Sim)** | Left Outer Pin (VCC) | `3V3` | 3.3V reference voltage (do not use 5V on ADC) |
| **Potentiometer (Soil Sim)** | Middle Pin (Wiper) | `GPIO 34` | Input-only ADC1 channel (safe during Wi-Fi use) |
| **Potentiometer (Soil Sim)** | Right Outer Pin (GND) | `GND` | Common ground rail |
| **DHT11 Sensor** | VCC (`+`) | `3V3` | 3.3V power rail |
| **DHT11 Sensor** | DATA (`S` / `OUT`) | `GPIO 4` | Requires 10 kOhm pull-up to `3V3` if bare 4-pin sensor |
| **DHT11 Sensor** | GND (`-`) | `GND` | Common ground rail |

## Wiring Verification Checklist
1. Confirm `GPIO 34` connects only to the middle wiper pin of the potentiometer, not an outer power pin.
2. Confirm both sensors share the exact same `GND` rail as the ESP32.
3. Confirm the potentiometer and DHT11 are powered from `3V3` so signal levels stay within the ESP32 3.3V logic limit.
4. Keep jumper wires short and firmly seated to minimize ADC noise and DHT11 timing errors.
