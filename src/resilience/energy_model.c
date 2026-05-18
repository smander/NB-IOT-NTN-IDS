#include "resilience/energy_model.h"

void energy_init(energy_model_t *em, float battery_mah, float voltage,
                 float harvest_rate_mj_per_tick) {
    em->max_energy_mj = battery_mah * voltage * 3.6f;
    em->energy_mj = em->max_energy_mj;
    em->harvest_rate_mj = harvest_rate_mj_per_tick;
    em->cost_classify = 0.08f;
    em->cost_transmit = 2800.0f;
    em->cost_receive = 1.0f;
    em->cost_idle = 0.0000825f;
    em->degraded_threshold_mj = em->max_energy_mj * 0.1f;
}

static float deduct(energy_model_t *em, float cost) {
    em->energy_mj -= cost;
    if (em->energy_mj < 0.0f) em->energy_mj = 0.0f;
    return em->energy_mj;
}

float energy_deduct_classify(energy_model_t *em) { return deduct(em, em->cost_classify); }
float energy_deduct_transmit(energy_model_t *em) { return deduct(em, em->cost_transmit); }
float energy_deduct_idle(energy_model_t *em) { return deduct(em, em->cost_idle); }

void energy_harvest_tick(energy_model_t *em) {
    em->energy_mj += em->harvest_rate_mj;
    if (em->energy_mj > em->max_energy_mj) em->energy_mj = em->max_energy_mj;
}

int energy_is_depleted(const energy_model_t *em) { return em->energy_mj <= 0.0f; }
int energy_is_degraded(const energy_model_t *em) { return em->energy_mj < em->degraded_threshold_mj; }
float energy_ratio(const energy_model_t *em) { return em->energy_mj / em->max_energy_mj; }
