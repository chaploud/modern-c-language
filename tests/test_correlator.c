#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include <quake/correlator.h>
#include <string.h>

static qk_event event_at(const char *sensor, uint64_t ts) {
    qk_event ev = {0};
    strncpy(ev.sensor_id, sensor, QK_SENSOR_ID_MAX - 1);
    ev.timestamp_ms = ts;
    return ev;
}

static void test_invalid_config(void **state) {
    (void)state;
    assert_null(qk_correlator_create((qk_correlator_config){.min_sensors = 0, .window_ms = 1000}));
    assert_null(qk_correlator_create((qk_correlator_config){.min_sensors = 3, .window_ms = 0}));
}

static void test_alert_when_enough_distinct_sensors(void **state) {
    (void)state;
    qk_correlator *c =
        qk_correlator_create((qk_correlator_config){.min_sensors = 3, .window_ms = 5000});
    assert_non_null(c);

    size_t count = 0;
    qk_event e1 = event_at("SITE-1", 1000);
    assert_false(qk_correlator_add(c, &e1, &count));
    assert_int_equal(count, 1);

    qk_event e2 = event_at("SITE-2", 1500);
    assert_false(qk_correlator_add(c, &e2, &count));
    assert_int_equal(count, 2);

    // 同じ観測点の重複は数を増やさない。
    qk_event e2dup = event_at("SITE-2", 1600);
    assert_false(qk_correlator_add(c, &e2dup, &count));
    assert_int_equal(count, 2);

    qk_event e3 = event_at("SITE-3", 2000);
    assert_true(qk_correlator_add(c, &e3, &count));  // 3 観測点に到達
    assert_int_equal(count, 3);

    qk_correlator_destroy(c);
}

static void test_window_expiry(void **state) {
    (void)state;
    qk_correlator *c =
        qk_correlator_create((qk_correlator_config){.min_sensors = 3, .window_ms = 1000});
    assert_non_null(c);

    size_t count = 0;
    qk_event e1 = event_at("SITE-1", 1000);
    qk_event e2 = event_at("SITE-2", 1200);
    (void)qk_correlator_add(c, &e1, &count);
    (void)qk_correlator_add(c, &e2, &count);
    assert_int_equal(count, 2);

    // 窓を大きく外れた時刻のイベントを入れると、古い記録は失効する。
    qk_event e_future = event_at("SITE-3", 10'000);
    assert_false(qk_correlator_add(c, &e_future, &count));
    assert_int_equal(count, 1);  // 古い 2 件は窓外、残るのは SITE-3 のみ

    qk_correlator_destroy(c);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_invalid_config),
        cmocka_unit_test(test_alert_when_enough_distinct_sensors),
        cmocka_unit_test(test_window_expiry),
    };
    return cmocka_run_group_tests(tests, nullptr, nullptr);
}
