#include "tq_ids/tq_nn.h"
#include "tq_ids/tq_quantize.h"
#include "tq_ids/tq_qjl.h"
#include "tq_ids/model_data.h"
#include <math.h>
#include <stddef.h>

static float buf_a[TQ_NN_MAX_DIM];
static float buf_b[TQ_NN_MAX_DIM];
static float rotated_input[TQ_NN_MAX_DIM];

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
) {
    const float *x = input;

#if PQ_BIT_WIDTH == 0
    const float *W = (const float *)packed_weights;
    for (int j = 0; j < out_dim; j++) {
        float sum = bias[j];
        for (int i = 0; i < in_dim; i++) {
            sum += W[j * in_dim + i] * x[i];
        }
        output[j] = apply_relu ? fmaxf(sum, 0.0f) : sum;
    }
#else
    #ifndef PQ_NO_ROTATION
    if (rotation_matrix != NULL) {
        tq_rotate_input(rotation_matrix, input, rotated_input, in_dim);
        x = rotated_input;
    }
    #endif

    for (int j = 0; j < out_dim; j++) {
        float sum = bias[j];
        for (int i = 0; i < in_dim; i++) {
            int idx_pos = j * in_dim + i;
            uint8_t idx;
            #if PQ_BIT_WIDTH == 4
                idx = tq_unpack_4bit(packed_weights, idx_pos);
            #elif PQ_BIT_WIDTH == 3
                idx = tq_unpack_3bit(packed_weights, idx_pos);
            #elif PQ_BIT_WIDTH == 8
                idx = tq_unpack_8bit(packed_weights, idx_pos);
            #endif
            sum += tq_dequantize(codebook, idx) * x[i];
        }
        output[j] = sum;
    }

    #ifdef PQ_ENABLE_QJL
    if (qjl_signs != NULL) {
        tq_qjl_correct(qjl_signs, codebook, packed_weights, x,
                       output, out_dim, in_dim, bit_width);
    }
    #endif

    if (apply_relu) {
        for (int j = 0; j < out_dim; j++) {
            if (output[j] < 0.0f) output[j] = 0.0f;
        }
    }
#endif
}

void tq_nn_softmax(float *x, int n) {
    float max_val = x[0];
    for (int i = 1; i < n; i++) {
        if (x[i] > max_val) max_val = x[i];
    }
    float sum = 0.0f;
    for (int i = 0; i < n; i++) {
        x[i] = expf(x[i] - max_val);
        sum += x[i];
    }
    for (int i = 0; i < n; i++) {
        x[i] /= sum;
    }
}

void tq_nn_forward(const float *input, float *output) {
    tq_nn_dense_layer(
        input, buf_a,
        #if PQ_BIT_WIDTH == 0
        (const uint8_t *)layer0_weights_fp32,
        #else
        layer0_packed_weights,
        #endif
        #if PQ_BIT_WIDTH > 0
        layer0_codebook,
        #else
        NULL,
        #endif
        #if PQ_BIT_WIDTH > 0 && !defined(PQ_NO_ROTATION)
        layer0_rotation,
        #else
        NULL,
        #endif
        #if defined(PQ_ENABLE_QJL) && PQ_BIT_WIDTH > 0
        layer0_qjl_signs,
        #else
        NULL,
        #endif
        layer0_bias,
        LAYER0_IN_DIM, LAYER0_OUT_DIM,
        PQ_BIT_WIDTH, 1
    );

    tq_nn_dense_layer(
        buf_a, buf_b,
        #if PQ_BIT_WIDTH == 0
        (const uint8_t *)layer1_weights_fp32,
        #else
        layer1_packed_weights,
        #endif
        #if PQ_BIT_WIDTH > 0
        layer1_codebook,
        #else
        NULL,
        #endif
        #if PQ_BIT_WIDTH > 0 && !defined(PQ_NO_ROTATION)
        layer1_rotation,
        #else
        NULL,
        #endif
        #if defined(PQ_ENABLE_QJL) && PQ_BIT_WIDTH > 0
        layer1_qjl_signs,
        #else
        NULL,
        #endif
        layer1_bias,
        LAYER1_IN_DIM, LAYER1_OUT_DIM,
        PQ_BIT_WIDTH, 1
    );

    tq_nn_dense_layer(
        buf_b, output,
        #if PQ_BIT_WIDTH == 0
        (const uint8_t *)layer2_weights_fp32,
        #else
        layer2_packed_weights,
        #endif
        #if PQ_BIT_WIDTH > 0
        layer2_codebook,
        #else
        NULL,
        #endif
        #if PQ_BIT_WIDTH > 0 && !defined(PQ_NO_ROTATION)
        layer2_rotation,
        #else
        NULL,
        #endif
        #if defined(PQ_ENABLE_QJL) && PQ_BIT_WIDTH > 0
        layer2_qjl_signs,
        #else
        NULL,
        #endif
        layer2_bias,
        LAYER2_IN_DIM, LAYER2_OUT_DIM,
        PQ_BIT_WIDTH, 0
    );

    tq_nn_softmax(output, MODEL_OUTPUT_DIM);
}
