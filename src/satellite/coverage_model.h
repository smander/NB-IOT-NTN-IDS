#ifndef COVERAGE_MODEL_H
#define COVERAGE_MODEL_H

#include <stdint.h>

#define MAX_PASSES 100

typedef struct {
    uint32_t start_sec;
    uint32_t end_sec;
    float max_elevation_deg;
} pass_entry_t;

typedef struct {
    pass_entry_t passes[MAX_PASSES];
    int num_passes;
} coverage_model_t;

int coverage_load(coverage_model_t *model, const char *csv_path);
int coverage_is_connected(const coverage_model_t *model, uint32_t tick);
uint32_t coverage_time_to_next_pass(const coverage_model_t *model, uint32_t tick);

#endif /* COVERAGE_MODEL_H */
