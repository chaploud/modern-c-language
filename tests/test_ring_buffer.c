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
    qk_ring_buffer_push(rb, 4.0);  // 最古の 1.0 を上書き
    assert_int_equal(qk_ring_buffer_size(rb), 3);
    assert_true(qk_ring_buffer_sum(rb) == 9.0);  // 2+3+4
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

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_create_and_capacity),
        cmocka_unit_test(test_zero_capacity_fails),
        cmocka_unit_test(test_push_and_fill),
        cmocka_unit_test(test_overwrite_oldest),
        cmocka_unit_test(test_clear),
    };
    return cmocka_run_group_tests(tests, nullptr, nullptr);
}
