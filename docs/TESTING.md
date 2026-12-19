# Testing and Verification Guide

## Pre-Flight Hardware Checklist
- Verify `GPIO 34` reads smoothly across the full 0% to 100% range as the potentiometer knob is turned.
- Verify `GPIO 4` returns valid temperature and humidity readings with `ESP_OK` and no checksum warnings.
- Verify the ESP32 acquires an IPv4 address and synchronizes SNTP time (timestamp switches from `UNSYNCED` to `YYYY-MM-DD HH:MM:SS PST`).

## Multi-Channel Verification Matrix

| Test Case | Action | Expected Result |
| :--- | :--- | :--- |
| **DRY Transition** | Turn potentiometer down into DRY range and hold across persistence count | All 4 channels receive a DRY alert card with matching moisture, temp, humidity, and timestamp |
| **NORMAL Recovery** | Turn potentiometer back to middle range and hold | Recovery/NORMAL notification dispatches cleanly across all 4 channels |
| **WET Transition** | Turn potentiometer up into WET range and hold | WET alert dispatches cleanly across all 4 channels |
| **Environmental Delta** | Warm or breathe gently near the DHT11 to shift temp/humidity | Delta alert fires with updated temperature and humidity readings |
| **Channel Failure Isolation** | Temporarily simulate a transient request failure in one service | The failed channel is invoked once. Independent sibling workers can continue. The current source does not retry the failed request, so retry acceptance remains pending implementation. |
