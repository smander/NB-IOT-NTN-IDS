#include "minunit.h"
#include "tq_ids/ids_classifier.h"

static const char *test_severity_mapping(void) {
    mu_assert_int_eq(SEVERITY_LOW, ids_class_severity(0));       /* Benign */
    mu_assert_int_eq(SEVERITY_CRITICAL, ids_class_severity(1));  /* Flood */
    mu_assert_int_eq(SEVERITY_NORMAL, ids_class_severity(2));    /* C2 Beacon */
    mu_assert_int_eq(SEVERITY_CRITICAL, ids_class_severity(3));  /* RACH Flood */
    mu_assert_int_eq(SEVERITY_NORMAL, ids_class_severity(4));    /* Spoofing */
    mu_assert_int_eq(SEVERITY_CRITICAL, ids_class_severity(5));  /* Exfiltration */
    mu_assert_int_eq(SEVERITY_LOW, ids_class_severity(255));     /* Unknown */
    return NULL;
}

int main(void) {
    mu_run_test(test_severity_mapping);
    mu_report();
}
