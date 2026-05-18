#ifndef IDS_CLASSIFIER_H
#define IDS_CLASSIFIER_H

#include <stdint.h>
#include "tq_ids/tq_nn.h"

typedef enum {
    SEVERITY_LOW = 0,
    SEVERITY_NORMAL = 1,
    SEVERITY_CRITICAL = 2,
} ids_severity_t;

typedef struct {
    uint8_t predicted_class;
    float confidence;
    ids_severity_t severity;
    int is_attack;
} ids_result_t;

ids_result_t ids_classify(const float *raw_features);
ids_severity_t ids_class_severity(uint8_t class_id);

#endif /* IDS_CLASSIFIER_H */
