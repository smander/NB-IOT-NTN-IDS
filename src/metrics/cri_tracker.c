#include "metrics/cri_tracker.h"

void cri_init(cri_tracker_t *cri, float baseline_accuracy) {
    cri->baseline_accuracy = (baseline_accuracy > 0.0f) ? baseline_accuracy : 1.0f;
    cri->total_ticks = 0;
    cri->connected_ticks = 0;
    cri->disconnected_ticks = 0;
    cri->window_tp = 0;
    cri->window_total = 0;
    cri->cri_sum = 0.0;
    cri->cri_connected_sum = 0.0;
    cri->cri_disconnected_sum = 0.0;
    cri->cri_connected_count = 0;
    cri->cri_disconnected_count = 0;
}

void cri_update(cri_tracker_t *cri, int correct, int connected) {
    cri->total_ticks++;
    cri->window_tp += correct;
    cri->window_total++;

    float current = cri_current(cri);
    cri->cri_sum += current;

    if (connected) {
        cri->connected_ticks++;
        cri->cri_connected_sum += current;
        cri->cri_connected_count++;
    } else {
        cri->disconnected_ticks++;
        cri->cri_disconnected_sum += current;
        cri->cri_disconnected_count++;
    }
}

float cri_current(const cri_tracker_t *cri) {
    if (cri->window_total == 0) return 1.0f;
    float acc = (float)cri->window_tp / (float)cri->window_total;
    return acc / cri->baseline_accuracy;
}

float cri_average(const cri_tracker_t *cri) {
    if (cri->total_ticks == 0) return 1.0f;
    return (float)(cri->cri_sum / cri->total_ticks);
}

float cri_connected_avg(const cri_tracker_t *cri) {
    if (cri->cri_connected_count == 0) return 1.0f;
    return (float)(cri->cri_connected_sum / cri->cri_connected_count);
}

float cri_disconnected_avg(const cri_tracker_t *cri) {
    if (cri->cri_disconnected_count == 0) return 1.0f;
    return (float)(cri->cri_disconnected_sum / cri->cri_disconnected_count);
}
