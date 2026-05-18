#ifndef ENERGY_MODEL_H
#define ENERGY_MODEL_H

typedef struct {
    float energy_mj;
    float max_energy_mj;
    float harvest_rate_mj;
    float cost_classify;
    float cost_transmit;
    float cost_receive;
    float cost_idle;
    float degraded_threshold_mj;
} energy_model_t;

void energy_init(energy_model_t *em, float battery_mah, float voltage,
                 float harvest_rate_mj_per_tick);
float energy_deduct_classify(energy_model_t *em);
float energy_deduct_transmit(energy_model_t *em);
float energy_deduct_idle(energy_model_t *em);
void energy_harvest_tick(energy_model_t *em);
int energy_is_depleted(const energy_model_t *em);
int energy_is_degraded(const energy_model_t *em);
float energy_ratio(const energy_model_t *em);

#endif /* ENERGY_MODEL_H */
