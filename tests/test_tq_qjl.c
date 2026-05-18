#include "minunit.h"
#include "tq_ids/tq_qjl.h"
#include <math.h>

static const char *test_qjl_get_sign(void) {
    uint8_t packed[] = {0xB4};
    mu_assert_int_eq(0, tq_qjl_get_sign(packed, 0));
    mu_assert_int_eq(0, tq_qjl_get_sign(packed, 1));
    mu_assert_int_eq(1, tq_qjl_get_sign(packed, 2));
    mu_assert_int_eq(0, tq_qjl_get_sign(packed, 3));
    mu_assert_int_eq(1, tq_qjl_get_sign(packed, 4));
    mu_assert_int_eq(1, tq_qjl_get_sign(packed, 5));
    mu_assert_int_eq(0, tq_qjl_get_sign(packed, 6));
    mu_assert_int_eq(1, tq_qjl_get_sign(packed, 7));
    return NULL;
}

static const char *test_qjl_correct_modifies_output(void) {
    /* 4-bit codebook needs 16 entries */
    float codebook[16] = {
        -1.0f, -0.86f, -0.71f, -0.57f, -0.43f, -0.29f, -0.14f, 0.0f,
         0.14f, 0.29f,  0.43f,  0.57f,  0.71f,  0.86f,  1.0f,  1.14f
    };
    uint8_t packed_w[] = {0x01, 0x23}; /* 2x2 matrix indices */
    float input[] = {1.0f, 1.0f};
    float output[] = {0.0f, 0.0f};
    uint8_t signs[] = {0x0F}; /* all 4 signs positive */

    tq_qjl_correct(signs, codebook, packed_w, input, output, 2, 2, 4);

    mu_assert("QJL should modify output[0]", output[0] != 0.0f);
    mu_assert("QJL should modify output[1]", output[1] != 0.0f);
    /* All signs=1 -> all corrections positive -> net correction positive */
    mu_assert("correction should be positive when all signs positive", output[0] > 0.0f);
    return NULL;
}

int main(void) {
    mu_run_test(test_qjl_get_sign);
    mu_run_test(test_qjl_correct_modifies_output);
    mu_report();
}
