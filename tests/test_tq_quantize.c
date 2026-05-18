#include "minunit.h"
#include "tq_ids/tq_quantize.h"
#include "tq_ids/tq_codebook.h"

static const char *test_unpack_4bit_basic(void) {
    uint8_t packed[] = {0xAB, 0xCD};
    mu_assert_int_eq(0x0A, tq_unpack_4bit(packed, 0));
    mu_assert_int_eq(0x0B, tq_unpack_4bit(packed, 1));
    mu_assert_int_eq(0x0C, tq_unpack_4bit(packed, 2));
    mu_assert_int_eq(0x0D, tq_unpack_4bit(packed, 3));
    return NULL;
}

static const char *test_unpack_3bit_basic(void) {
    uint8_t packed[] = {0x88, 0xC6, 0xFA};
    mu_assert_int_eq(0, tq_unpack_3bit(packed, 0));
    mu_assert_int_eq(1, tq_unpack_3bit(packed, 1));
    mu_assert_int_eq(2, tq_unpack_3bit(packed, 2));
    mu_assert_int_eq(3, tq_unpack_3bit(packed, 3));
    mu_assert_int_eq(4, tq_unpack_3bit(packed, 4));
    mu_assert_int_eq(5, tq_unpack_3bit(packed, 5));
    mu_assert_int_eq(6, tq_unpack_3bit(packed, 6));
    mu_assert_int_eq(7, tq_unpack_3bit(packed, 7));
    return NULL;
}

static const char *test_unpack_8bit(void) {
    uint8_t packed[] = {42, 100, 255};
    mu_assert_int_eq(42, tq_unpack_8bit(packed, 0));
    mu_assert_int_eq(100, tq_unpack_8bit(packed, 1));
    mu_assert_int_eq(255, tq_unpack_8bit(packed, 2));
    return NULL;
}

static const char *test_dequantize(void) {
    float codebook[] = {-1.0f, -0.5f, 0.0f, 0.5f, 1.0f};
    mu_assert_float_eq(-1.0f, tq_dequantize(codebook, 0), 1e-6f);
    mu_assert_float_eq(0.5f, tq_dequantize(codebook, 3), 1e-6f);
    return NULL;
}

static const char *test_rotate_input(void) {
    float Pi[] = {1, 0, 0,  0, 1, 0,  0, 0, 1};
    float input[] = {1.0f, 2.0f, 3.0f};
    float output[3];
    tq_rotate_input(Pi, input, output, 3);
    mu_assert_float_eq(1.0f, output[0], 1e-6f);
    mu_assert_float_eq(2.0f, output[1], 1e-6f);
    mu_assert_float_eq(3.0f, output[2], 1e-6f);

    float Pi2[] = {0, 1, 0,  1, 0, 0,  0, 0, 1};
    tq_rotate_input(Pi2, input, output, 3);
    mu_assert_float_eq(2.0f, output[0], 1e-6f);
    mu_assert_float_eq(1.0f, output[1], 1e-6f);
    mu_assert_float_eq(3.0f, output[2], 1e-6f);
    return NULL;
}

static const char *test_codebook_size(void) {
    mu_assert_int_eq(8, tq_codebook_size(3));
    mu_assert_int_eq(16, tq_codebook_size(4));
    mu_assert_int_eq(256, tq_codebook_size(8));
    mu_assert_int_eq(0, tq_codebook_size(5));
    return NULL;
}

int main(void) {
    mu_run_test(test_unpack_4bit_basic);
    mu_run_test(test_unpack_3bit_basic);
    mu_run_test(test_unpack_8bit);
    mu_run_test(test_dequantize);
    mu_run_test(test_rotate_input);
    mu_run_test(test_codebook_size);
    mu_report();
}
