#ifndef TQ_NN_H
#define TQ_NN_H

#include <stdint.h>

#define TQ_NN_MAX_DIM 64

void tq_nn_forward(const float *input, float *output);

void tq_nn_dense_layer(
    const float *input,
    float *output,
    const uint8_t *packed_weights,
    const float *codebook,
    const float *rotation_matrix,
    const uint8_t *qjl_signs,
    const float *bias,
    int in_dim, int out_dim,
    int bit_width,
    int apply_relu
);

void tq_nn_softmax(float *x, int n);

#endif /* TQ_NN_H */
