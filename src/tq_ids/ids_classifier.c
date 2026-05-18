#include "tq_ids/ids_classifier.h"
#include "traffic/flow_normalizer.h"

static float normalized_buf[NUM_FEATURES];
static float output_buf[NUM_CLASSES];

ids_severity_t ids_class_severity(uint8_t class_id) {
    switch (class_id) {
        case 0: return SEVERITY_LOW;       /* Benign */
        case 1: return SEVERITY_CRITICAL;  /* Flood */
        case 2: return SEVERITY_NORMAL;    /* C2 Beacon */
        case 3: return SEVERITY_CRITICAL;  /* RACH Flood */
        case 4: return SEVERITY_NORMAL;    /* Spoofing/Replay */
        case 5: return SEVERITY_CRITICAL;  /* Data Exfiltration */
        default: return SEVERITY_LOW;
    }
}

ids_result_t ids_classify(const float *raw_features) {
    ids_result_t result;

    for (int i = 0; i < NUM_FEATURES; i++) {
        float range = feature_max[i] - feature_min[i];
        normalized_buf[i] = (raw_features[i] - feature_min[i]) / range;
        if (normalized_buf[i] < 0.0f) normalized_buf[i] = 0.0f;
        if (normalized_buf[i] > 1.0f) normalized_buf[i] = 1.0f;
    }

    tq_nn_forward(normalized_buf, output_buf);

    int best = 0;
    float best_score = output_buf[0];
    for (int i = 1; i < NUM_CLASSES; i++) {
        if (output_buf[i] > best_score) {
            best_score = output_buf[i];
            best = i;
        }
    }

    result.predicted_class = (uint8_t)best;
    result.confidence = best_score;
    result.is_attack = (best > 0) ? 1 : 0;
    result.severity = ids_class_severity((uint8_t)best);

    return result;
}
