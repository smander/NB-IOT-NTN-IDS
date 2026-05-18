#include "minunit.h"
#include "traffic/flow_feeder.h"

static const char *test_flow_feeder_open_missing_file(void) {
    flow_feeder_t feeder;
    int ret = flow_feeder_open(&feeder, "/nonexistent/path.bin");
    mu_assert_int_eq(-1, ret);
    return NULL;
}

int main(void) {
    mu_run_test(test_flow_feeder_open_missing_file);
    mu_report();
}
