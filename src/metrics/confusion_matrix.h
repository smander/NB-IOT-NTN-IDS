#ifndef CONFUSION_MATRIX_H
#define CONFUSION_MATRIX_H

#include <stdint.h>

#define CM_MAX_CLASSES 34

typedef struct {
    uint32_t matrix[CM_MAX_CLASSES][CM_MAX_CLASSES];
    uint32_t total;
    int num_classes;
} confusion_matrix_t;

void cm_init(confusion_matrix_t *cm, int num_classes);
void cm_update(confusion_matrix_t *cm, uint8_t true_label, uint8_t predicted);
float cm_accuracy(const confusion_matrix_t *cm);
float cm_precision(const confusion_matrix_t *cm, int class_id);
float cm_recall(const confusion_matrix_t *cm, int class_id);
float cm_f1(const confusion_matrix_t *cm, int class_id);
float cm_weighted_f1(const confusion_matrix_t *cm);
uint32_t cm_tp(const confusion_matrix_t *cm, int class_id);
uint32_t cm_fn(const confusion_matrix_t *cm, int class_id);

#endif /* CONFUSION_MATRIX_H */
