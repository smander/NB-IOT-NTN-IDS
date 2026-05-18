#include "traffic/flow_feeder.h"
#include <string.h>

int flow_feeder_open(flow_feeder_t *feeder, const char *path) {
    memset(feeder, 0, sizeof(*feeder));
    feeder->file = fopen(path, "rb");
    if (!feeder->file) return -1;

    if (fread(&feeder->num_samples, sizeof(uint32_t), 1, feeder->file) != 1) return -1;
    if (fread(&feeder->num_features, sizeof(uint32_t), 1, feeder->file) != 1) return -1;

    feeder->current_index = 0;
    return 0;
}

int flow_feeder_next(flow_feeder_t *feeder, flow_sample_t *sample) {
    if (feeder->current_index >= feeder->num_samples) {
        flow_feeder_reset(feeder);
    }

    if (fread(sample->features, sizeof(float), feeder->num_features, feeder->file) != feeder->num_features) {
        return -1;
    }
    if (fread(&sample->true_label, sizeof(uint8_t), 1, feeder->file) != 1) {
        return -1;
    }

    feeder->current_index++;
    return 0;
}

void flow_feeder_reset(flow_feeder_t *feeder) {
    fseek(feeder->file, 2 * sizeof(uint32_t), SEEK_SET);
    feeder->current_index = 0;
}

void flow_feeder_close(flow_feeder_t *feeder) {
    if (feeder->file) {
        fclose(feeder->file);
        feeder->file = NULL;
    }
}
