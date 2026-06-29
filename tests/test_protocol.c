#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include <math.h>
#include <quake/protocol.h>
#include <stdlib.h>
#include <string.h>

static qk_event sample_event(void) {
    qk_event ev = {0};
    strncpy(ev.sensor_id, "SITE-XYZ", QK_SENSOR_ID_MAX - 1);
    ev.timestamp_ms = 1'700'000'000'000u;
    ev.pga = 1.234;
    ev.sta_lta_ratio = 7.5;
    ev.magnitude_est = 4.2;
    ev.severity = QK_SEVERITY_MODERATE;
    return ev;
}

static void assert_event_equal(const qk_event *a, const qk_event *b) {
    assert_string_equal(a->sensor_id, b->sensor_id);
    assert_int_equal(a->timestamp_ms, b->timestamp_ms);
    assert_true(fabs(a->pga - b->pga) < 1e-9);
    assert_true(fabs(a->sta_lta_ratio - b->sta_lta_ratio) < 1e-9);
    assert_true(fabs(a->magnitude_est - b->magnitude_est) < 1e-9);
    assert_int_equal(a->severity, b->severity);
}

static void test_json_roundtrip(void **state) {
    (void)state;
    qk_event in = sample_event();
    char *json = nullptr;
    size_t len = 0;
    assert_int_equal(qk_event_to_json(&in, &json, &len), QK_OK);
    assert_non_null(json);
    assert_true(len > 0);

    qk_event out = {0};
    assert_int_equal(qk_event_from_json(json, len, &out), QK_OK);
    assert_event_equal(&in, &out);
    free(json);
}

static void test_frame_roundtrip(void **state) {
    (void)state;
    qk_event in = sample_event();
    uint8_t *frame = nullptr;
    size_t frame_len = 0;
    assert_int_equal(qk_frame_encode(&in, &frame, &frame_len), QK_OK);
    assert_true(frame_len > QK_FRAME_HEADER_LEN);

    qk_event out = {0};
    size_t consumed = 0;
    assert_int_equal(qk_frame_decode(frame, frame_len, &out, &consumed), QK_OK);
    assert_int_equal(consumed, frame_len);
    assert_event_equal(&in, &out);
    free(frame);
}

static void test_frame_incomplete(void **state) {
    (void)state;
    qk_event in = sample_event();
    uint8_t *frame = nullptr;
    size_t frame_len = 0;
    assert_int_equal(qk_frame_encode(&in, &frame, &frame_len), QK_OK);

    qk_event out = {0};
    size_t consumed = 0;
    // ヘッダだけ、ペイロード途中、ともに INCOMPLETE になる。
    assert_int_equal(qk_frame_decode(frame, 2, &out, &consumed), QK_ERR_INCOMPLETE);
    assert_int_equal(qk_frame_decode(frame, frame_len - 1, &out, &consumed), QK_ERR_INCOMPLETE);
    free(frame);
}

static void test_frame_oversized_length(void **state) {
    (void)state;
    // 長さ前置きが上限超過なら RANGE で拒否する（過大確保を防ぐ）。
    uint8_t header[QK_FRAME_HEADER_LEN] = {0xFF, 0xFF, 0xFF, 0xFF};
    qk_event out = {0};
    size_t consumed = 0;
    assert_int_equal(qk_frame_decode(header, sizeof header, &out, &consumed), QK_ERR_RANGE);
}

static void test_invalid_json(void **state) {
    (void)state;
    const char *bad = "{ not valid json";
    qk_event out = {0};
    assert_int_equal(qk_event_from_json(bad, strlen(bad), &out), QK_ERR_PARSE);

    // 構文は正しいが必須フィールドが欠けている場合も PARSE。
    const char *missing = "{\"sensor_id\":\"X\"}";
    assert_int_equal(qk_event_from_json(missing, strlen(missing), &out), QK_ERR_PARSE);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_json_roundtrip),
        cmocka_unit_test(test_frame_roundtrip),
        cmocka_unit_test(test_frame_incomplete),
        cmocka_unit_test(test_frame_oversized_length),
        cmocka_unit_test(test_invalid_json),
    };
    return cmocka_run_group_tests(tests, nullptr, nullptr);
}
