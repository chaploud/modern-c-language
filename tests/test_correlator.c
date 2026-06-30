#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include <quake/correlator.h>
#include <quake/event.h>
#include <stdio.h>

static qk_event sensor_event(const char *sensor) {
    qk_event ev = {0};
    qk_event_set_sensor_id(&ev, sensor);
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

    // now_ms（受信時刻）はすべて窓 5000ms 以内に収める。
    size_t count = 0;
    qk_event e1 = sensor_event("SITE-1");
    assert_false(qk_correlator_add(c, &e1, 1000, &count));
    assert_int_equal(count, 1);

    qk_event e2 = sensor_event("SITE-2");
    assert_false(qk_correlator_add(c, &e2, 1500, &count));
    assert_int_equal(count, 2);

    // 同じ観測点の重複は数を増やさない。
    qk_event e2dup = sensor_event("SITE-2");
    assert_false(qk_correlator_add(c, &e2dup, 1600, &count));
    assert_int_equal(count, 2);

    qk_event e3 = sensor_event("SITE-3");
    assert_true(qk_correlator_add(c, &e3, 2000, &count)); // 3 観測点に到達
    assert_int_equal(count, 3);

    qk_correlator_destroy(c);
}

static void test_window_expiry(void **state) {
    (void)state;
    qk_correlator *c =
        qk_correlator_create((qk_correlator_config){.min_sensors = 3, .window_ms = 1000});
    assert_non_null(c);

    size_t count = 0;
    qk_event e1 = sensor_event("SITE-1");
    qk_event e2 = sensor_event("SITE-2");
    (void)qk_correlator_add(c, &e1, 1000, &count);
    (void)qk_correlator_add(c, &e2, 1200, &count);
    assert_int_equal(count, 2);

    // 受信時刻が窓を大きく超えると、古い記録は失効する。
    qk_event e3 = sensor_event("SITE-3");
    assert_false(qk_correlator_add(c, &e3, 10'000, &count));
    assert_int_equal(count, 1); // 古い 2 件は窓外、残るのは SITE-3 のみ

    qk_correlator_destroy(c);
}

// 回帰テスト: 信頼できない event->timestamp_ms が異常な未来値でも、窓は受信時刻
// （now_ms）基準なので壊れない。以前は max_ts 汚染で広域アラートが恒久抑制されていた。
static void test_malicious_timestamp_does_not_poison_window(void **state) {
    (void)state;
    qk_correlator *c =
        qk_correlator_create((qk_correlator_config){.min_sensors = 3, .window_ms = 5000});
    assert_non_null(c);

    size_t count = 0;
    // 1 件目が遠い未来の timestamp を主張する（が、受信時刻 now_ms は普通）。
    qk_event bad = sensor_event("SITE-1");
    bad.timestamp_ms = 9'000'000'000'000ull; // はるか未来
    (void)qk_correlator_add(c, &bad, 1000, &count);

    // 後続の正常な観測点が、汚染されずにきちんと数えられる。
    qk_event e2 = sensor_event("SITE-2");
    qk_event e3 = sensor_event("SITE-3");
    (void)qk_correlator_add(c, &e2, 1500, &count);
    assert_true(qk_correlator_add(c, &e3, 2000, &count));
    assert_int_equal(count, 3); // 広域アラート成立（汚染されていない）

    qk_correlator_destroy(c);
}

// realloc による容量拡張（初期 16）の経路を踏む。
static void test_growth_beyond_initial_capacity(void **state) {
    (void)state;
    qk_correlator *c =
        qk_correlator_create((qk_correlator_config){.min_sensors = 20, .window_ms = 100'000});
    assert_non_null(c);

    size_t count = 0;
    bool alert = false;
    for (int i = 0; i < 25; i++) {
        char id[QK_SENSOR_ID_MAX];
        (void)snprintf(id, sizeof id, "SITE-%02d", i);
        qk_event e = sensor_event(id);
        alert = qk_correlator_add(c, &e, 1000u + (uint64_t)i, &count);
    }
    assert_int_equal(count, 25); // 25 観測点すべて窓内・相異なる
    assert_true(alert);          // min_sensors=20 を超える
    qk_correlator_destroy(c);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_invalid_config),
        cmocka_unit_test(test_alert_when_enough_distinct_sensors),
        cmocka_unit_test(test_window_expiry),
        cmocka_unit_test(test_malicious_timestamp_does_not_poison_window),
        cmocka_unit_test(test_growth_beyond_initial_capacity),
    };
    return cmocka_run_group_tests(tests, nullptr, nullptr);
}
