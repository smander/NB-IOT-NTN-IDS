#include "minunit.h"
#include "tq_ids/tq_nn.h"
#include <math.h>

static const char *test_softmax_basic(void) {
    float x[] = {1.0f, 2.0f, 3.0f};
    tq_nn_softmax(x, 3);
    float sum = x[0] + x[1] + x[2];
    mu_assert_float_eq(1.0f, sum, 1e-5f);
    mu_assert("x[2] > x[1]", x[2] > x[1]);
    mu_assert("x[1] > x[0]", x[1] > x[0]);
    mu_assert_float_eq(0.0900f, x[0], 0.001f);
    mu_assert_float_eq(0.2447f, x[1], 0.001f);
    mu_assert_float_eq(0.6652f, x[2], 0.001f);
    return NULL;
}

static const char *test_softmax_numerical_stability(void) {
    float x[] = {1000.0f, 1001.0f, 1002.0f};
    tq_nn_softmax(x, 3);
    float sum = x[0] + x[1] + x[2];
    mu_assert_float_eq(1.0f, sum, 1e-5f);
    mu_assert("no NaN", !isnan(x[0]) && !isnan(x[1]) && !isnan(x[2]));
    return NULL;
}

int main(void) {
    mu_run_test(test_softmax_basic);
    mu_run_test(test_softmax_numerical_stability);
    mu_report();
}
