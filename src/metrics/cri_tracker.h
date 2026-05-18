#ifndef CRI_TRACKER_H
#define CRI_TRACKER_H

#include <stdint.h>

typedef struct {
    float baseline_accuracy;
    uint32_t total_ticks;
    uint32_t connected_ticks;
    uint32_t disconnected_ticks;
    uint32_t window_tp;
    uint32_t window_total;
    double cri_sum;
    double cri_connected_sum;
    double cri_disconnected_sum;
    uint32_t cri_connected_count;
    uint32_t cri_disconnected_count;
} cri_tracker_t;

void cri_init(cri_tracker_t *cri, float baseline_accuracy);
void cri_update(cri_tracker_t *cri, int correct, int connected);
float cri_current(const cri_tracker_t *cri);
float cri_average(const cri_tracker_t *cri);
float cri_connected_avg(const cri_tracker_t *cri);
float cri_disconnected_avg(const cri_tracker_t *cri);

#endif /* CRI_TRACKER_H */
