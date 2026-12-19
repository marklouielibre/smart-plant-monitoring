# Monitoring States and Alert Rules

## Soil Moisture States
Analog readings from `GPIO 34` are normalized into percentage bands representing three plant hydration states:
- **DRY:** Soil moisture falls below the dry threshold; watering is required.
- **NORMAL:** Soil moisture sits within the target healthy operating range.
- **WET:** Soil moisture exceeds the upper wet threshold; overwatering risk.

## Stability Filters
- **State Persistence (Debounce):** A new soil state must remain consistent across consecutive readings before triggering a state-change notification, preventing false alerts from noisy ADC samples or brief potentiometer adjustments.
- **Cooldown Enforcement:** Repeated alerts for the same condition are rate-limited by a cooldown window to avoid spamming notification channels.
- **Environmental Delta Triggers:** Significant shifts in ambient temperature or relative humidity from the DHT11 generate environmental change alerts even when soil state remains unchanged.

## Notification Card Format
All four channels (Gmail, Telegram, Discord, and ntfy) share an emoji-free, structured layout containing:
- Alert category and current soil state
- Soil moisture percentage
- Ambient temperature (C) and humidity (%)
- Synchronized local timestamp (PST)
