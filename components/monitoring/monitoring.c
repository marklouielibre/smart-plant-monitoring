#include "monitoring.h"
#include <stdio.h>
#include <string.h>

// B10K Potentiometer default calibration (12-bit ADC1: 0 - 4095)
// Swap these values if turning the knob clockwise decreases raw ADC.
#define ADC_DRY_REF         0
#define ADC_WET_REF         4095
#define DRY_THRESHOLD       1365
#define WET_THRESHOLD       2730

// Policy defaults from project brief
#define PERSISTENCE_COUNT   3
#define COOLDOWN_MS         (15LL * 60LL * 1000LL) // 15 minutes
#define PLANT_ID            "PLANT-01"

void monitor_init(monitor_ctx_t *ctx)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->confirmed_state = SOIL_STATE_UNKNOWN;
    ctx->candidate_state = SOIL_STATE_UNKNOWN;
    ctx->last_alert_state = SOIL_STATE_UNKNOWN;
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

    // Require 3 successive valid readings to confirm a state
    if (ctx->consecutive_count < PERSISTENCE_COUNT) {
        return false;
    }

    bool state_changed = (current != ctx->confirmed_state);
    bool is_initial = !ctx->initial_report_sent;
    if (!state_changed && !is_initial) {
        return false;
    }

    // Check 15-minute cooldown for repeated identical alerts
    bool in_cooldown = (!is_initial &&
                        current == ctx->last_alert_state &&
                        (reading->timestamp_ms - ctx->last_alert_ms) < COOLDOWN_MS);
    if (in_cooldown) {
        return false;
    }

    // Populate notification event
    memset(out_event, 0, sizeof(*out_event));
    strncpy(out_event->plant_id, PLANT_ID, sizeof(out_event->plant_id) - 1);
    out_event->prev_state = ctx->confirmed_state;
    out_event->new_state = current;
    out_event->temperature_c = reading->temperature_c;
    out_event->humidity_pct = reading->humidity_pct;
    out_event->raw_adc = reading->raw_adc;
    out_event->moisture_pct = adc_to_moisture_pct(reading->raw_adc);
    out_event->timestamp_ms = reading->timestamp_ms;

    if (is_initial) {
        snprintf(out_event->reason, sizeof(out_event->reason), "Initial status report");
        ctx->initial_report_sent = true;
    } else if (current == SOIL_STATE_NORMAL) {
        snprintf(out_event->reason, sizeof(out_event->reason), "Recovery to NORMAL");
    } else {
        snprintf(out_event->reason, sizeof(out_event->reason),
                 "Alert: %s -> %s", soil_state_to_str(ctx->confirmed_state),
                 soil_state_to_str(current));
    }

    ctx->confirmed_state = current;
    ctx->last_alert_state = current;
    ctx->last_alert_ms = reading->timestamp_ms;
    return true;
}
