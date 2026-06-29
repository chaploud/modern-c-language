#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include <math.h>
#include <quake/event.h>
#include <string.h>

static void test_classify_thresholds(void **state) {
    (void)state;
    assert_int_equal(qk_classify(0.1), QK_SEVERITY_INFO);
    assert_int_equal(qk_classify(0.5), QK_SEVERITY_MINOR);
    assert_int_equal(qk_classify(1.5), QK_SEVERITY_MODERATE);
    assert_int_equal(qk_classify(5.0), QK_SEVERITY_SEVERE);
}

static void test_magnitude_monotonic(void **state) {
    (void)state;
    assert_true(qk_estimate_magnitude(0.0) == 0.0);
    // PGA が大きいほどマグニチュード推定も大きい（単調増加）。
    assert_true(qk_estimate_magnitude(1.0) < qk_estimate_magnitude(5.0));
    assert_true(qk_estimate_magnitude(5.0) < qk_estimate_magnitude(20.0));
}

static void test_severity_name(void **state) {
    (void)state;
    assert_string_equal(qk_severity_name(QK_SEVERITY_INFO), "INFO");
    assert_string_equal(qk_severity_name(QK_SEVERITY_SEVERE), "SEVERE");
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_classify_thresholds),
        cmocka_unit_test(test_magnitude_monotonic),
        cmocka_unit_test(test_severity_name),
    };
    return cmocka_run_group_tests(tests, nullptr, nullptr);
}
