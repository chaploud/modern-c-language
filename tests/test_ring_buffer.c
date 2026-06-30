#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include <quake/ring_buffer.h>

static void test_create_and_capacity(void **state) {
    (void)state;
    qk_ring_buffer *rb = qk_ring_buffer_create(4);
    assert_non_null(rb);
    assert_int_equal(qk_ring_buffer_capacity(rb), 4);
    assert_int_equal(qk_ring_buffer_size(rb), 0);
    assert_false(qk_ring_buffer_full(rb));
    qk_ring_buffer_destroy(rb);
}

static void test_zero_capacity_fails(void **state) {
    (void)state;
    assert_null(qk_ring_buffer_create(0));
}

static void test_push_and_fill(void **state) {
    (void)state;
    qk_ring_buffer *rb = qk_ring_buffer_create(3);
    qk_ring_buffer_push(rb, 1.0);
    qk_ring_buffer_push(rb, 2.0);
    assert_int_equal(qk_ring_buffer_size(rb), 2);
    assert_false(qk_ring_buffer_full(rb));
    qk_ring_buffer_push(rb, 3.0);
    assert_true(qk_ring_buffer_full(rb));
    assert_int_equal(qk_ring_buffer_size(rb), 3);
    assert_true(qk_ring_buffer_sum(rb) == 6.0);
    assert_true(qk_ring_buffer_mean(rb) == 2.0);
    qk_ring_buffer_destroy(rb);
}

static void test_overwrite_oldest(void **state) {
    (void)state;
    qk_ring_buffer *rb = qk_ring_buffer_create(3);
    qk_ring_buffer_push(rb, 1.0);
    qk_ring_buffer_push(rb, 2.0);
    qk_ring_buffer_push(rb, 3.0);
    qk_ring_buffer_push(rb, 4.0); // 最古の 1.0 を上書き
    assert_int_equal(qk_ring_buffer_size(rb), 3);
    assert_true(qk_ring_buffer_sum(rb) == 9.0); // 2+3+4
    qk_ring_buffer_destroy(rb);
}

static void test_clear(void **state) {
    (void)state;
    qk_ring_buffer *rb = qk_ring_buffer_create(2);
    qk_ring_buffer_push(rb, 5.0);
    qk_ring_buffer_clear(rb);
    assert_int_equal(qk_ring_buffer_size(rb), 0);
    assert_true(qk_ring_buffer_sum(rb) == 0.0);
    assert_true(qk_ring_buffer_mean(rb) == 0.0);
    qk_ring_buffer_destroy(rb);
}

// 複数回ラップしても sum/mean が「直近 N 要素」と一致する
// （最古を差し引くランニング合計の維持が肝。STA/LTA の土台）。
static void test_sum_across_multiple_wraps(void **state) {
    (void)state;
    const size_t cap = 4;
    qk_ring_buffer *rb = qk_ring_buffer_create(cap);
    for (int i = 1; i <= 12; i++) { // 3 周ぶん push
        qk_ring_buffer_push(rb, (double)i);
    }
    // 直近 4 要素は 9,10,11,12 → 合計 42。
    assert_true(qk_ring_buffer_sum(rb) == 42.0);
    assert_true(qk_ring_buffer_mean(rb) == 10.5);
    qk_ring_buffer_destroy(rb);
}

// 容量 1: 最初の上書き（count==capacity 分岐）を確実に踏む。
static void test_capacity_one(void **state) {
    (void)state;
    qk_ring_buffer *rb = qk_ring_buffer_create(1);
    qk_ring_buffer_push(rb, 3.0);
    qk_ring_buffer_push(rb, 7.0); // 3.0 を上書き
    assert_int_equal(qk_ring_buffer_size(rb), 1);
    assert_true(qk_ring_buffer_full(rb));
    assert_true(qk_ring_buffer_sum(rb) == 7.0);
    qk_ring_buffer_destroy(rb);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_create_and_capacity),
        cmocka_unit_test(test_zero_capacity_fails),
        cmocka_unit_test(test_push_and_fill),
        cmocka_unit_test(test_overwrite_oldest),
        cmocka_unit_test(test_clear),
        cmocka_unit_test(test_sum_across_multiple_wraps),
        cmocka_unit_test(test_capacity_one),
    };
    return cmocka_run_group_tests(tests, nullptr, nullptr);
}
