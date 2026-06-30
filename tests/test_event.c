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
    assert_string_equal(qk_severity_name(QK_SEVERITY_MINOR), "MINOR");
    assert_string_equal(qk_severity_name(QK_SEVERITY_MODERATE), "MODERATE");
    assert_string_equal(qk_severity_name(QK_SEVERITY_SEVERE), "SEVERE");
}

// 分類の境界値（< か <= かが分かれる点）をピンポイントで確認する。
static void test_classify_boundaries(void **state) {
    (void)state;
    // 実装は < 比較なので、境界値そのものは上のクラスに入る。
    assert_int_equal(qk_classify(0.25), QK_SEVERITY_MINOR);
    assert_int_equal(qk_classify(0.80), QK_SEVERITY_MODERATE);
    assert_int_equal(qk_classify(2.50), QK_SEVERITY_SEVERE);
    // 負の PGA は INFO（最小クラス）。
    assert_int_equal(qk_classify(-1.0), QK_SEVERITY_INFO);
}

static void test_magnitude_nonpositive(void **state) {
    (void)state;
    assert_true(qk_estimate_magnitude(0.0) == 0.0);
    assert_true(qk_estimate_magnitude(-5.0) == 0.0); // 非正は 0.0
}

static void test_set_sensor_id_truncates_and_terminates(void **state) {
    (void)state;
    qk_event e = {0};
    // 上限を超える長い ID は切り詰められ、必ず NUL 終端される。
    qk_event_set_sensor_id(&e, "0123456789012345678901234567890123456789");
    assert_int_equal(e.sensor_id[QK_SENSOR_ID_MAX - 1], '\0');
    assert_int_equal(strlen(e.sensor_id), QK_SENSOR_ID_MAX - 1);
    // 短い ID はそのまま入る。
    qk_event_set_sensor_id(&e, "SITE-9");
    assert_string_equal(e.sensor_id, "SITE-9");
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_classify_thresholds),
        cmocka_unit_test(test_magnitude_monotonic),
        cmocka_unit_test(test_severity_name),
        cmocka_unit_test(test_classify_boundaries),
        cmocka_unit_test(test_magnitude_nonpositive),
        cmocka_unit_test(test_set_sensor_id_truncates_and_terminates),
    };
    return cmocka_run_group_tests(tests, nullptr, nullptr);
}
