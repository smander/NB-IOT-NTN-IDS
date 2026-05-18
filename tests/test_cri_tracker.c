#include "minunit.h"
#include "metrics/cri_tracker.h"

static const char *test_cri_perfect_accuracy(void) {
    cri_tracker_t cri;
    cri_init(&cri, 0.97f);
    for (int i = 0; i < 100; i++) {
        cri_update(&cri, 1, i < 50);
    }
    float avg = cri_average(&cri);
    mu_assert("CRI should be >= 1.0 with perfect accuracy", avg >= 1.0f);
    return NULL;
}

static const char *test_cri_zero_accuracy(void) {
    cri_tracker_t cri;
    cri_init(&cri, 0.97f);
    for (int i = 0; i < 100; i++) {
        cri_update(&cri, 0, 0);
    }
    float avg = cri_average(&cri);
    mu_assert_float_eq(0.0f, avg, 0.01f);
    return NULL;
}

int main(void) {
    mu_run_test(test_cri_perfect_accuracy);
    mu_run_test(test_cri_zero_accuracy);
    mu_report();
}
