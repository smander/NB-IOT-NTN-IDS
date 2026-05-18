/* MinUnit -- a minimal unit testing framework for C
 * Based on: http://www.jera.com/techinfo/jtns/jtn002.html
 * Extended with test counting and float comparison. */

#ifndef MINUNIT_H
#define MINUNIT_H

#include <stdio.h>
#include <math.h>

static int mu_tests_run = 0;
static int mu_tests_passed = 0;

#define mu_assert(message, test) do { \
    if (!(test)) { \
        printf("  FAIL: %s\n    at %s:%d\n", message, __FILE__, __LINE__); \
        return message; \
    } \
} while (0)

#define mu_assert_int_eq(expected, actual) do { \
    int _e = (expected), _a = (actual); \
    if (_e != _a) { \
        printf("  FAIL: expected %d, got %d\n    at %s:%d\n", _e, _a, __FILE__, __LINE__); \
        return "integer equality assertion failed"; \
    } \
} while (0)

#define mu_assert_float_eq(expected, actual, tol) do { \
    float _e = (expected), _a = (actual), _t = (tol); \
    if (fabsf(_e - _a) > _t) { \
        printf("  FAIL: expected %.6f, got %.6f (tol=%.6f)\n    at %s:%d\n", \
               _e, _a, _t, __FILE__, __LINE__); \
        return "float equality assertion failed"; \
    } \
} while (0)

#define mu_run_test(test) do { \
    const char *message = test(); \
    mu_tests_run++; \
    if (message) { \
        printf("FAIL: %s\n", #test); \
    } else { \
        mu_tests_passed++; \
        printf("PASS: %s\n", #test); \
    } \
} while (0)

#define mu_report() do { \
    printf("\n%d/%d tests passed\n", mu_tests_passed, mu_tests_run); \
    return (mu_tests_passed == mu_tests_run) ? 0 : 1; \
} while (0)

#endif /* MINUNIT_H */
