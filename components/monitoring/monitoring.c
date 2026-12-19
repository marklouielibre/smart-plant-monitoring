#include "monitoring.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// B10K Potentiometer default calibration (12-bit ADC1: 0 - 4095)
// Swap these values if turning the knob clockwise decreases raw ADC.
#define ADC_DRY_REF         0
#define ADC_WET_REF         4095
#define DRY_THRESHOLD       1365
#define WET_THRESHOLD       2730

// Significant change (delta) thresholds for Temperature & Humidity
#define TEMP_DELTA_C        2.0f                    // Notify on >= 2.0 C rise or drop
#define RH_DELTA_PCT        5.0f                    // Notify on >= 5.0% rise or drop
#define ENV_COOLDOWN_MS     (60LL * 1000LL)         // 1 minute cooldown for env alerts

// Soil policy defaults from project brief
#define PERSISTENCE_COUNT   3
#define COOLDOWN_MS         (15LL * 60LL * 1000LL)  // 15 minutes for repeated soil alerts
#define PLANT_ID            "PLANT-01"

static bool s_env_baseline_set = false;
static float s_last_reported_temp_c = 0.0f;
static float s_last_reported_rh_pct = 0.0f;
static int64_t s_last_env_alert_ms = -ENV_COOLDOWN_MS;

void monitor_init(monitor_ctx_t *ctx)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->confirmed_state = SOIL_STATE_UNKNOWN;
    ctx->candidate_state = SOIL_STATE_UNKNOWN;
    ctx->last_alert_state = SOIL_STATE_UNKNOWN;
    s_env_baseline_set = false;
    s_last_reported_temp_c = 0.0f;
    s_last_reported_rh_pct = 0.0f;
    s_last_env_alert_ms = -ENV_COOLDOWN_MS;
}

const char *soil_state_to_str(soil_state_t state)
{
    switch (state) {
        case SOIL_STATE_DRY:    return "DRY";
        case SOIL_STATE_NORMAL: return "NORMAL";
        case SOIL_STATE_WET:    return "WET";
        default:                return "UNKNOWN";
    }
}

int adc_to_moisture_pct(int raw_adc)
{
    if (raw_adc <= ADC_DRY_REF) return 0;
    if (raw_adc >= ADC_WET_REF) return 100;
    return (int)(((long)(raw_adc - ADC_DRY_REF) * 100L) / (ADC_WET_REF - ADC_DRY_REF));
}

soil_state_t classify_moisture(int raw_adc)
{
    if (raw_adc < DRY_THRESHOLD) {
        return SOIL_STATE_DRY;
    } else if (raw_adc > WET_THRESHOLD) {
        return SOIL_STATE_WET;
    }
    return SOIL_STATE_NORMAL;
}

static bool check_env_change(const sensor_reading_t *reading, char *reason_buf, size_t buf_len)
{
    // Skip uninitialized DHT11 readings (0.0 C / 0.0 %)
    if (reading->temperature_c <= 0.1f && reading->humidity_pct <= 0.1f) {
        return false;
    }

    // Record the first valid reading as the baseline
    if (!s_env_baseline_set) {
        s_last_reported_temp_c = reading->temperature_c;
        s_last_reported_rh_pct = reading->humidity_pct;
        s_env_baseline_set = true;
        return false;
    }

    // Respect short cooldown between environment alerts
    if ((reading->timestamp_ms - s_last_env_alert_ms) < ENV_COOLDOWN_MS) {
        return false;
    }

    float temp_diff = reading->temperature_c - s_last_reported_temp_c;
    float rh_diff   = reading->humidity_pct - s_last_reported_rh_pct;

    bool temp_changed = (fabsf(temp_diff) >= TEMP_DELTA_C);
    bool rh_changed   = (fabsf(rh_diff) >= RH_DELTA_PCT);

    if (temp_changed && rh_changed) {
        snprintf(reason_buf, buf_len,
                 "Temp %s (%.1f->%.1f C) & RH %s (%.1f->%.1f%%)",
                 temp_diff > 0 ? "rose" : "dropped",
                 s_last_reported_temp_c, reading->temperature_c,
                 rh_diff > 0 ? "rose" : "dropped",
                 s_last_reported_rh_pct, reading->humidity_pct);
        return true;
    }
    if (temp_changed) {
        snprintf(reason_buf, buf_len,
                 "Temp %s (%.1f C -> %.1f C)",
                 temp_diff > 0 ? "rose" : "dropped",
                 s_last_reported_temp_c, reading->temperature_c);
        return true;
    }
    if (rh_changed) {
        snprintf(reason_buf, buf_len,
                 "Humidity %s (%.1f%% -> %.1f%%)",
                 rh_diff > 0 ? "rose" : "dropped",
                 s_last_reported_rh_pct, reading->humidity_pct);
        return true;
    }

    return false;
}

static void fill_event(notify_event_t *out_event, const monitor_ctx_t *ctx,
                       const sensor_reading_t *reading, soil_state_t current,
                       const char *reason)
{
    memset(out_event, 0, sizeof(*out_event));
    strncpy(out_event->plant_id, PLANT_ID, sizeof(out_event->plant_id) - 1);
    out_event->prev_state = ctx->confirmed_state;
    out_event->new_state = current;
    out_event->temperature_c = reading->temperature_c;
    out_event->humidity_pct = reading->humidity_pct;
    out_event->raw_adc = reading->raw_adc;
    out_event->moisture_pct = adc_to_moisture_pct(reading->raw_adc);
    out_event->timestamp_ms = reading->timestamp_ms;
    snprintf(out_event->reason, sizeof(out_event->reason), "%s", reason);
}

bool monitor_process_reading(monitor_ctx_t *ctx,
                             const sensor_reading_t *reading,
                             notify_event_t *out_event)
{
    if (!reading->valid || reading->raw_adc < 0 || reading->raw_adc > 4095) {
        return false;
    }

    soil_state_t current = classify_moisture(reading->raw_adc);

    if (current == ctx->candidate_state) {
        ctx->consecutive_count++;
    } else {
        ctx->candidate_state = current;
        ctx->consecutive_count = 1;
    }

    // Require 3 successive valid readings to confirm a soil state
    if (ctx->consecutive_count < PERSISTENCE_COUNT) {
        return false;
    }

    bool state_changed = (current != ctx->confirmed_state);
    bool is_initial = !ctx->initial_report_sent;

    // 1) Check Soil Moisture State Changes (or Initial Report)
    if (state_changed || is_initial) {
        bool in_cooldown = (!is_initial &&
                            current == ctx->last_alert_state &&
                            (reading->timestamp_ms - ctx->last_alert_ms) < COOLDOWN_MS);
        if (!in_cooldown) {
            char reason[64];
            if (is_initial) {
                snprintf(reason, sizeof(reason), "Initial status report");
                ctx->initial_report_sent = true;
            } else if (current == SOIL_STATE_NORMAL) {
                snprintf(reason, sizeof(reason), "Recovery to NORMAL");
            } else {
                snprintf(reason, sizeof(reason),
                         "Alert: %s -> %s", soil_state_to_str(ctx->confirmed_state),
                         soil_state_to_str(current));
            }

            fill_event(out_event, ctx, reading, current, reason);
            ctx->confirmed_state = current;
            ctx->last_alert_state = current;
            ctx->last_alert_ms = reading->timestamp_ms;
            if (reading->temperature_c > 0.1f || reading->humidity_pct > 0.1f) {
                s_last_reported_temp_c = reading->temperature_c;
                s_last_reported_rh_pct = reading->humidity_pct;
                s_env_baseline_set = true;
            }
            return true;
        }
    }

    // 2) Check Significant Temperature & Humidity Changes (rise or drop)
    char env_reason[64];
    if (check_env_change(reading, env_reason, sizeof(env_reason))) {
        fill_event(out_event, ctx, reading, current, env_reason);
        s_last_reported_temp_c = reading->temperature_c;
        s_last_reported_rh_pct = reading->humidity_pct;
        s_last_env_alert_ms = reading->timestamp_ms;
        return true;
    }

    return false;
}
