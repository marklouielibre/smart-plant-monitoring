#ifndef MONITORING_H
#define MONITORING_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    SOIL_STATE_UNKNOWN = 0,
    SOIL_STATE_DRY,
    SOIL_STATE_NORMAL,
    SOIL_STATE_WET
} soil_state_t;

typedef struct {
    float temperature_c;
    float humidity_pct;
    int raw_adc;
    bool valid;
    int64_t timestamp_ms;
} sensor_reading_t;

typedef struct {
    char plant_id[32];
    soil_state_t prev_state;
    soil_state_t new_state;
    float temperature_c;
    float humidity_pct;
    int raw_adc;
    int moisture_pct;
    int64_t timestamp_ms;
    char reason[64];
} notify_event_t;

typedef struct {
    soil_state_t confirmed_state;
    soil_state_t candidate_state;
    int consecutive_count;
    int64_t last_alert_ms;
    soil_state_t last_alert_state;
    bool initial_report_sent;
} monitor_ctx_t;

void monitor_init(monitor_ctx_t *ctx);
const char *soil_state_to_str(soil_state_t state);
int adc_to_moisture_pct(int raw_adc);
soil_state_t classify_moisture(int raw_adc);
bool monitor_process_reading(monitor_ctx_t *ctx,
                             const sensor_reading_t *reading,
                             notify_event_t *out_event);

#endif // MONITORING_H
