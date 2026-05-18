#include "tq_ids/tq_qjl.h"
#include "tq_ids/tq_quantize.h"
#include <math.h>

int tq_qjl_get_sign(const uint8_t *packed_signs, int index) {
    return (packed_signs[index / 8] >> (index % 8)) & 1;
}

void tq_qjl_correct(const uint8_t *packed_signs,
                    const float *codebook,
                    const uint8_t *packed_weights,
                    const float *input,
                    float *output,
                    int out_dim, int in_dim, int bit_width) {
    int n_levels = 1 << bit_width;
    float step_sum = 0.0f;
    for (int k = 1; k < n_levels; k++) {
        step_sum += fabsf(codebook[k] - codebook[k-1]);
    }
    float avg_half_step = step_sum / (2.0f * (n_levels - 1));

    for (int j = 0; j < out_dim; j++) {
        float correction = 0.0f;
        for (int i = 0; i < in_dim; i++) {
            int sign_idx = j * in_dim + i;
            int sign = tq_qjl_get_sign(packed_signs, sign_idx);
            float sign_val = (sign == 1) ? 1.0f : -1.0f;
            correction += sign_val * avg_half_step * input[i];
        }
        output[j] += correction;
    }
}
