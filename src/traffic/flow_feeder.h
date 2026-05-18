#ifndef FLOW_FEEDER_H
#define FLOW_FEEDER_H

#include <stdint.h>
#include <stdio.h>

typedef struct {
    FILE *file;
    uint32_t num_samples;
    uint32_t num_features;
    uint32_t current_index;
} flow_feeder_t;

typedef struct {
    float features[20];
    uint8_t true_label;
} flow_sample_t;

int flow_feeder_open(flow_feeder_t *feeder, const char *path);
int flow_feeder_next(flow_feeder_t *feeder, flow_sample_t *sample);
void flow_feeder_reset(flow_feeder_t *feeder);
void flow_feeder_close(flow_feeder_t *feeder);

#endif /* FLOW_FEEDER_H */
