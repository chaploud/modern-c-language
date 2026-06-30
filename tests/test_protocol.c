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

// 連結された 2 フレームを順に復号し、consumed が各フレーム長に一致することを確認する
// （サーバーの再組み立てループはこの consumed の正確さに依存する）。
static void test_frame_multi_decode(void **state) {
    (void)state;
    qk_event a = sample_event();
    qk_event_set_sensor_id(&a, "SITE-A");
    qk_event b = sample_event();
    qk_event_set_sensor_id(&b, "SITE-B");
    b.pga = 9.9;

    uint8_t *fa = nullptr;
    uint8_t *fb = nullptr;
    size_t la = 0;
    size_t lb = 0;
    assert_int_equal(qk_frame_encode(&a, &fa, &la), QK_OK);
    assert_int_equal(qk_frame_encode(&b, &fb, &lb), QK_OK);

    uint8_t *buf = malloc(la + lb);
    assert_non_null(buf);
    memcpy(buf, fa, la);
    memcpy(buf + la, fb, lb);

    qk_event out = {0};
    size_t consumed = 0;
    assert_int_equal(qk_frame_decode(buf, la + lb, &out, &consumed), QK_OK);
    assert_int_equal(consumed, la);
    assert_string_equal(out.sensor_id, "SITE-A");

    assert_int_equal(qk_frame_decode(buf + la, lb, &out, &consumed), QK_OK);
    assert_int_equal(consumed, lb);
    assert_string_equal(out.sensor_id, "SITE-B");

    free(fa);
    free(fb);
    free(buf);
}

// 壊れた JSON でもフレーム境界が確定していれば QK_ERR_PARSE + consumed=フレーム長を返す
// （呼び出し側がその 1 フレームだけ捨てて次へ進めるための契約）。
static void test_frame_parse_sets_consumed(void **state) {
    (void)state;
    const char *bad = "not json!";
    const uint32_t plen = (uint32_t)strlen(bad);
    uint8_t buf[64];
    buf[0] = (uint8_t)(plen >> 24);
    buf[1] = (uint8_t)(plen >> 16);
    buf[2] = (uint8_t)(plen >> 8);
    buf[3] = (uint8_t)plen;
    memcpy(buf + 4, bad, plen);

    qk_event out = {0};
    size_t consumed = 0;
    assert_int_equal(qk_frame_decode(buf, 4 + plen, &out, &consumed), QK_ERR_PARSE);
    assert_int_equal(consumed, 4 + plen);
}

// 範囲外の severity は列挙の端へクランプされる。
static void test_severity_clamp(void **state) {
    (void)state;
    const char *hi = "{\"sensor_id\":\"X\",\"timestamp_ms\":1,\"pga\":0.1,"
                     "\"sta_lta_ratio\":1,\"magnitude_est\":1,\"severity\":99}";
    qk_event out = {0};
    assert_int_equal(qk_event_from_json(hi, strlen(hi), &out), QK_OK);
    assert_int_equal(out.severity, QK_SEVERITY_SEVERE);

    const char *lo = "{\"sensor_id\":\"X\",\"timestamp_ms\":1,\"pga\":0.1,"
                     "\"sta_lta_ratio\":1,\"magnitude_est\":1,\"severity\":-5}";
    assert_int_equal(qk_event_from_json(lo, strlen(lo), &out), QK_OK);
    assert_int_equal(out.severity, QK_SEVERITY_INFO);
}

// 上限超えの sensor_id は黙って切り詰めず QK_ERR_RANGE で拒否する。
static void test_sensor_id_too_long_rejected(void **state) {
    (void)state;
    const char *j = "{\"sensor_id\":\"0123456789012345678901234567890123456789\","
                    "\"timestamp_ms\":1,\"pga\":0.1,\"sta_lta_ratio\":1,"
                    "\"magnitude_est\":1,\"severity\":1}";
    qk_event out = {0};
    assert_int_equal(qk_event_from_json(j, strlen(j), &out), QK_ERR_RANGE);
}

// NUL 終端されていない sensor_id を渡すと QK_ERR_RANGE（境界外読み取りを防ぐ）。
static void test_to_json_rejects_unterminated_sensor_id(void **state) {
    (void)state;
    qk_event e = sample_event();
    memset(e.sensor_id, 'A', QK_SENSOR_ID_MAX); // 32 バイト全部非 NUL = 終端なし
    char *json = nullptr;
    size_t n = 0;
    assert_int_equal(qk_event_to_json(&e, &json, &n), QK_ERR_RANGE);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_json_roundtrip),
        cmocka_unit_test(test_frame_roundtrip),
        cmocka_unit_test(test_frame_incomplete),
        cmocka_unit_test(test_frame_oversized_length),
        cmocka_unit_test(test_invalid_json),
        cmocka_unit_test(test_frame_multi_decode),
        cmocka_unit_test(test_frame_parse_sets_consumed),
        cmocka_unit_test(test_severity_clamp),
        cmocka_unit_test(test_sensor_id_too_long_rejected),
        cmocka_unit_test(test_to_json_rejects_unterminated_sensor_id),
    };
    return cmocka_run_group_tests(tests, nullptr, nullptr);
}
