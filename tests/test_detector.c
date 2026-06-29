#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include <quake/detector.h>

static qk_detector_config valid_config(void) {
    return (qk_detector_config){
        .sta_window = 5,
        .lta_window = 50,
        .trigger_ratio = 4.0,
        .detrigger_ratio = 1.5,
    };
}

static void test_invalid_config_returns_null(void **state) {
    (void)state;
    qk_detector_config c = valid_config();
    c.sta_window = 0;
    assert_null(qk_detector_create(c));

    c = valid_config();
    c.lta_window = c.sta_window;  // lta は sta より大きい必要がある
    assert_null(qk_detector_create(c));

    c = valid_config();
    c.trigger_ratio = 0.0;
    assert_null(qk_detector_create(c));
}

static void test_warmup_does_not_trigger(void **state) {
    (void)state;
    qk_detector *d = qk_detector_create(valid_config());
    assert_non_null(d);
    // LTA 窓が満ちる前は、大きな入力でも発報しない。
    for (size_t i = 0; i < 10; i++) {
        qk_detector_result r = qk_detector_process(d, 100.0);
        assert_false(r.triggered);
    }
    qk_detector_destroy(d);
}

static void test_triggers_on_burst(void **state) {
    (void)state;
    qk_detector *d = qk_detector_create(valid_config());
    assert_non_null(d);

    // 背景（一定の小さな揺れ）で LTA を満たす。
    for (size_t i = 0; i < 60; i++) {
        (void)qk_detector_process(d, 1.0);
    }
    // 大きなバーストを入れると STA/LTA 比が跳ね上がり発報する。
    bool saw_onset = false;
    bool saw_triggered = false;
    for (size_t i = 0; i < 10; i++) {
        qk_detector_result r = qk_detector_process(d, 10.0);
        saw_onset = saw_onset || r.onset;
        saw_triggered = saw_triggered || r.triggered;
    }
    assert_true(saw_onset);
    assert_true(saw_triggered);
    qk_detector_destroy(d);
}

static void test_detrigger_after_quiet(void **state) {
    (void)state;
    qk_detector *d = qk_detector_create(valid_config());
    for (size_t i = 0; i < 60; i++) {
        (void)qk_detector_process(d, 1.0);
    }
    for (size_t i = 0; i < 10; i++) {
        (void)qk_detector_process(d, 10.0);  // 発報させる
    }
    // 再び静かになれば、いずれ発報状態を抜ける。
    bool released = false;
    for (size_t i = 0; i < 200; i++) {
        qk_detector_result r = qk_detector_process(d, 1.0);
        if (!r.triggered) {
            released = true;
            break;
        }
    }
    assert_true(released);
    qk_detector_destroy(d);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_invalid_config_returns_null),
        cmocka_unit_test(test_warmup_does_not_trigger),
        cmocka_unit_test(test_triggers_on_burst),
        cmocka_unit_test(test_detrigger_after_quiet),
    };
    return cmocka_run_group_tests(tests, nullptr, nullptr);
}
