#include "minunit.h"
#include "satellite/coverage_model.h"

static const char *test_coverage_inline(void) {
    coverage_model_t model;
    model.num_passes = 2;
    model.passes[0] = (pass_entry_t){.start_sec = 100, .end_sec = 200, .max_elevation_deg = 70.0f};
    model.passes[1] = (pass_entry_t){.start_sec = 500, .end_sec = 600, .max_elevation_deg = 65.0f};

    mu_assert_int_eq(0, coverage_is_connected(&model, 50));
    mu_assert_int_eq(1, coverage_is_connected(&model, 150));
    mu_assert_int_eq(0, coverage_is_connected(&model, 300));
    mu_assert_int_eq(1, coverage_is_connected(&model, 550));

    mu_assert_int_eq(50, (int)coverage_time_to_next_pass(&model, 50));
    mu_assert_int_eq(0, (int)coverage_time_to_next_pass(&model, 150));
    mu_assert_int_eq(200, (int)coverage_time_to_next_pass(&model, 300));
    return NULL;
}

int main(void) {
    mu_run_test(test_coverage_inline);
    mu_report();
}
