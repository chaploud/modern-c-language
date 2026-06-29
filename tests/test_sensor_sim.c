#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include <math.h>
#include <quake/sensor_sim.h>

static qk_sensor_sim_config base_config(uint64_t seed) {
    return (qk_sensor_sim_config){
        .seed = seed,
        .sample_rate_hz = 100.0,
        .noise_amplitude = 0.01,
        .quake_amplitude = 2.0,
        .quake_frequency = 5.0,
        .quake_onset_sample = 100,
        .quake_decay = 0.999,
    };
}

static void test_invalid_rate(void **state) {
    (void)state;
    qk_sensor_sim_config c = base_config(1);
    c.sample_rate_hz = 0.0;
    assert_null(qk_sensor_sim_create(c));
}

static void test_deterministic(void **state) {
    (void)state;
    // 同じ seed なら完全に同じ列を生成する（テストの再現性のため）。
    qk_sensor_sim *a = qk_sensor_sim_create(base_config(42));
    qk_sensor_sim *b = qk_sensor_sim_create(base_config(42));
    assert_non_null(a);
    assert_non_null(b);
    for (size_t i = 0; i < 50; i++) {
        assert_true(qk_sensor_sim_next(a) == qk_sensor_sim_next(b));
    }
    qk_sensor_sim_destroy(a);
    qk_sensor_sim_destroy(b);
}

static void test_quake_increases_amplitude(void **state) {
    (void)state;
    qk_sensor_sim *s = qk_sensor_sim_create(base_config(7));
    assert_non_null(s);

    // onset 前は背景ノイズのみ（小さい）。
    double before_peak = 0.0;
    for (size_t i = 0; i < 100; i++) {
        double v = fabs(qk_sensor_sim_next(s));
        before_peak = v > before_peak ? v : before_peak;
    }
    // onset 後は地震波が重畳して振幅が大きくなる。
    double after_peak = 0.0;
    for (size_t i = 0; i < 100; i++) {
        double v = fabs(qk_sensor_sim_next(s));
        after_peak = v > after_peak ? v : after_peak;
    }
    assert_true(after_peak > before_peak * 10.0);
    qk_sensor_sim_destroy(s);
}

static void test_elapsed_ms(void **state) {
    (void)state;
    qk_sensor_sim *s = qk_sensor_sim_create(base_config(1));
    for (size_t i = 0; i < 100; i++) {
        (void)qk_sensor_sim_next(s);
    }
    // 100 Hz で 100 サンプル = 1000 ms。
    assert_int_equal(qk_sensor_sim_elapsed_ms(s), 1000);
    qk_sensor_sim_destroy(s);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_invalid_rate),
        cmocka_unit_test(test_deterministic),
        cmocka_unit_test(test_quake_increases_amplitude),
        cmocka_unit_test(test_elapsed_ms),
    };
    return cmocka_run_group_tests(tests, nullptr, nullptr);
}
