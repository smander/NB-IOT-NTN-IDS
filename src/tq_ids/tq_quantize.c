#include "tq_ids/tq_quantize.h"

uint8_t tq_unpack_4bit(const uint8_t *packed, int index) {
    uint8_t byte = packed[index / 2];
    if (index % 2 == 0) {
        return (byte >> 4) & 0x0F;
    } else {
        return byte & 0x0F;
    }
}

uint8_t tq_unpack_3bit(const uint8_t *packed, int index) {
    int group = index / 8;
    int offset = index % 8;
    int bit_pos = offset * 3;
    uint32_t word = (uint32_t)packed[group * 3]
                  | ((uint32_t)packed[group * 3 + 1] << 8)
                  | ((uint32_t)packed[group * 3 + 2] << 16);
    return (uint8_t)((word >> bit_pos) & 0x07);
}

uint8_t tq_unpack_8bit(const uint8_t *packed, int index) {
    return packed[index];
}

float tq_dequantize(const float *codebook, uint8_t index) {
    return codebook[index];
}

void tq_rotate_input(const float *rotation_matrix, const float *input,
                     float *output, int dim) {
    for (int i = 0; i < dim; i++) {
        float sum = 0.0f;
        for (int j = 0; j < dim; j++) {
            sum += rotation_matrix[i * dim + j] * input[j];
        }
        output[i] = sum;
    }
}
