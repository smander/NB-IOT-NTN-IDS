#ifndef TQ_QUANTIZE_H
#define TQ_QUANTIZE_H

#include <stdint.h>

uint8_t tq_unpack_4bit(const uint8_t *packed, int index);
uint8_t tq_unpack_3bit(const uint8_t *packed, int index);
uint8_t tq_unpack_8bit(const uint8_t *packed, int index);
float tq_dequantize(const float *codebook, uint8_t index);
void tq_rotate_input(const float *rotation_matrix, const float *input,
                     float *output, int dim);

#endif /* TQ_QUANTIZE_H */
