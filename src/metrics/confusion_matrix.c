#include "metrics/confusion_matrix.h"
#include <string.h>

void cm_init(confusion_matrix_t *cm, int num_classes) {
    memset(cm, 0, sizeof(*cm));
    cm->num_classes = num_classes;
}

void cm_update(confusion_matrix_t *cm, uint8_t true_label, uint8_t predicted) {
    if (true_label < cm->num_classes && predicted < cm->num_classes) {
        cm->matrix[true_label][predicted]++;
        cm->total++;
    }
}

uint32_t cm_tp(const confusion_matrix_t *cm, int c) {
    return cm->matrix[c][c];
}

uint32_t cm_fn(const confusion_matrix_t *cm, int c) {
    uint32_t fn = 0;
    for (int j = 0; j < cm->num_classes; j++) {
        if (j != c) fn += cm->matrix[c][j];
    }
    return fn;
}

float cm_accuracy(const confusion_matrix_t *cm) {
    if (cm->total == 0) return 0.0f;
    uint32_t correct = 0;
    for (int i = 0; i < cm->num_classes; i++) {
        correct += cm->matrix[i][i];
    }
    return (float)correct / (float)cm->total;
}

float cm_precision(const confusion_matrix_t *cm, int c) {
    uint32_t tp = cm_tp(cm, c);
    uint32_t predicted_positive = 0;
    for (int i = 0; i < cm->num_classes; i++) {
        predicted_positive += cm->matrix[i][c];
    }
    return (predicted_positive > 0) ? (float)tp / (float)predicted_positive : 0.0f;
}

float cm_recall(const confusion_matrix_t *cm, int c) {
    uint32_t tp = cm_tp(cm, c);
    uint32_t actual_positive = 0;
    for (int j = 0; j < cm->num_classes; j++) {
        actual_positive += cm->matrix[c][j];
    }
    return (actual_positive > 0) ? (float)tp / (float)actual_positive : 0.0f;
}

float cm_f1(const confusion_matrix_t *cm, int c) {
    float p = cm_precision(cm, c);
    float r = cm_recall(cm, c);
    return (p + r > 0.0f) ? 2.0f * p * r / (p + r) : 0.0f;
}

float cm_weighted_f1(const confusion_matrix_t *cm) {
    float weighted_sum = 0.0f;
    for (int c = 0; c < cm->num_classes; c++) {
        uint32_t support = 0;
        for (int j = 0; j < cm->num_classes; j++) {
            support += cm->matrix[c][j];
        }
        if (support > 0) {
            weighted_sum += cm_f1(cm, c) * (float)support;
        }
    }
    return (cm->total > 0) ? weighted_sum / (float)cm->total : 0.0f;
}
