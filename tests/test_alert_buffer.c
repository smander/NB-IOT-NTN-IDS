#include "minunit.h"
#include "resilience/alert_buffer.h"

static const char *test_alert_push_and_count(void) {
    alert_buffer_t buf;
    alert_buffer_init(&buf);
    mu_assert_int_eq(0, alert_buffer_count(&buf));

    alert_entry_t e = {.timestamp = 1, .attack_class = 5, .confidence = 0.9f, .priority = 2};
    alert_buffer_push(&buf, &e);
    mu_assert_int_eq(1, alert_buffer_count(&buf));
    return NULL;
}

static const char *test_alert_flush_priority_order(void) {
    alert_buffer_t buf;
    alert_buffer_init(&buf);

    alert_entry_t low = {.timestamp = 1, .attack_class = 1, .confidence = 0.5f, .priority = 0};
    alert_entry_t crit = {.timestamp = 2, .attack_class = 5, .confidence = 0.9f, .priority = 2};
    alert_entry_t norm = {.timestamp = 3, .attack_class = 3, .confidence = 0.7f, .priority = 1};

    alert_buffer_push(&buf, &low);
    alert_buffer_push(&buf, &crit);
    alert_buffer_push(&buf, &norm);

    alert_entry_t out[3];
    int flushed = alert_buffer_flush(&buf, out, 3);
    mu_assert_int_eq(3, flushed);
    mu_assert_int_eq(2, out[0].priority);
    mu_assert_int_eq(1, out[1].priority);
    mu_assert_int_eq(0, out[2].priority);
    mu_assert_int_eq(0, alert_buffer_count(&buf));
    return NULL;
}

int main(void) {
    mu_run_test(test_alert_push_and_count);
    mu_run_test(test_alert_flush_priority_order);
    mu_report();
}
