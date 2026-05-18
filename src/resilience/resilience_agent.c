#include "resilience/resilience_agent.h"

void resilience_agent_init(resilience_agent_t *agent,
                          const coverage_model_t *coverage,
                          float battery_mah, float voltage,
                          float harvest_rate_mj) {
    agent->mode = MODE_DISCONNECTED;
    alert_buffer_init(&agent->alerts);
    energy_init(&agent->energy, battery_mah, voltage, harvest_rate_mj);
    agent->coverage = coverage;
    agent->total_classified = 0;
    agent->total_alerts = 0;
    agent->total_transmitted = 0;
    agent->total_skipped = 0;
    agent->degraded_interval = 10;
    agent->degraded_counter = 0;
}

ids_result_t resilience_agent_tick(resilience_agent_t *agent,
                                  const float *raw_features,
                                  uint32_t tick) {
    ids_result_t result = {0};
    int connected = coverage_is_connected(agent->coverage, tick);

    if (energy_is_depleted(&agent->energy)) {
        agent->mode = MODE_UNPROTECTED;
    } else if (energy_is_degraded(&agent->energy)) {
        agent->mode = MODE_DEGRADED;
    } else if (connected) {
        agent->mode = MODE_CONNECTED;
    } else {
        agent->mode = MODE_DISCONNECTED;
    }

    energy_harvest_tick(&agent->energy);

    if (agent->mode == MODE_UNPROTECTED) {
        energy_deduct_idle(&agent->energy);
        result.predicted_class = 255;
        agent->total_skipped++;
        return result;
    }

    if (agent->mode == MODE_DEGRADED) {
        agent->degraded_counter++;
        if (agent->degraded_counter < agent->degraded_interval) {
            energy_deduct_idle(&agent->energy);
            result.predicted_class = 255;
            agent->total_skipped++;
            return result;
        }
        agent->degraded_counter = 0;
    }

    result = ids_classify(raw_features);
    energy_deduct_classify(&agent->energy);
    agent->total_classified++;

    if (result.is_attack) {
        alert_entry_t alert = {
            .timestamp = tick,
            .attack_class = result.predicted_class,
            .confidence = result.confidence,
            .priority = (uint8_t)result.severity,
        };
        alert_buffer_push(&agent->alerts, &alert);
        agent->total_alerts++;
    }

    if (connected && alert_buffer_count(&agent->alerts) > 0) {
        alert_entry_t flushed[16];
        int n = alert_buffer_flush(&agent->alerts, flushed, 16);
        for (int i = 0; i < n; i++) {
            energy_deduct_transmit(&agent->energy);
            agent->total_transmitted++;
        }
    }

    return result;
}

resilience_mode_t resilience_agent_mode(const resilience_agent_t *agent) {
    return agent->mode;
}
