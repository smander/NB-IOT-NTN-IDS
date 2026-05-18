#include "satellite/coverage_model.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int coverage_load(coverage_model_t *model, const char *csv_path) {
    memset(model, 0, sizeof(*model));
    FILE *f = fopen(csv_path, "r");
    if (!f) return -1;

    char line[256];
    if (!fgets(line, sizeof(line), f)) { fclose(f); return -1; }

    while (fgets(line, sizeof(line), f) && model->num_passes < MAX_PASSES) {
        pass_entry_t *p = &model->passes[model->num_passes];
        float elev;
        if (sscanf(line, "%u,%u,%f", &p->start_sec, &p->end_sec, &elev) >= 3) {
            p->max_elevation_deg = elev;
            model->num_passes++;
        }
    }

    fclose(f);
    return 0;
}

int coverage_is_connected(const coverage_model_t *model, uint32_t tick) {
    for (int i = 0; i < model->num_passes; i++) {
        if (tick >= model->passes[i].start_sec && tick < model->passes[i].end_sec) {
            return 1;
        }
    }
    return 0;
}

uint32_t coverage_time_to_next_pass(const coverage_model_t *model, uint32_t tick) {
    for (int i = 0; i < model->num_passes; i++) {
        if (tick >= model->passes[i].start_sec && tick < model->passes[i].end_sec) {
            return 0;
        }
        if (model->passes[i].start_sec > tick) {
            return model->passes[i].start_sec - tick;
        }
    }
    return UINT32_MAX;
}
