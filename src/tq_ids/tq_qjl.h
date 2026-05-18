#ifndef TQ_QJL_H
#define TQ_QJL_H

#include <stdint.h>

int tq_qjl_get_sign(const uint8_t *packed_signs, int index);

void tq_qjl_correct(const uint8_t *packed_signs,
                    const float *codebook,
                    const uint8_t *packed_weights,
                    const float *input,
                    float *output,
                    int out_dim, int in_dim, int bit_width);

#endif /* TQ_QJL_H */
