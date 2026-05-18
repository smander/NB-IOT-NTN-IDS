#ifndef RESILIENCE_AGENT_H
#define RESILIENCE_AGENT_H

#include "resilience/alert_buffer.h"
#include "resilience/energy_model.h"
#include "satellite/coverage_model.h"
#include "tq_ids/ids_classifier.h"

typedef enum {
    MODE_CONNECTED = 0,
    MODE_DISCONNECTED,
    MODE_DEGRADED,
    MODE_UNPROTECTED,
} resilience_mode_t;

typedef struct {
    resilience_mode_t mode;
    alert_buffer_t alerts;
    energy_model_t energy;
    const coverage_model_t *coverage;
    uint32_t total_classified;
    uint32_t total_alerts;
    uint32_t total_transmitted;
    uint32_t total_skipped;
    int degraded_interval;
    int degraded_counter;
} resilience_agent_t;

void resilience_agent_init(resilience_agent_t *agent,
                          const coverage_model_t *coverage,
                          float battery_mah, float voltage,
                          float harvest_rate_mj);

ids_result_t resilience_agent_tick(resilience_agent_t *agent,
                                  const float *raw_features,
                                  uint32_t tick);

resilience_mode_t resilience_agent_mode(const resilience_agent_t *agent);

#endif /* RESILIENCE_AGENT_H */
