#include "quake/protocol.h"

#include <stdckdint.h>
#include <stdlib.h>
#include <string.h>

#include <cjson/cJSON.h>

// ── JSON シリアライズ ────────────────────────────────────────────

qk_status qk_event_to_json(const qk_event *event, char **out, size_t *out_len) {
    // sensor_id は固定長配列だが NUL 終端は呼び出し側の契約。終端されていない
    // バッファをそのまま cJSON（内部で strlen）へ渡すと境界外読み取りになるため、
    // 範囲内に終端があることをここで確かめる（無ければ不正入力として拒否）。
    if (strnlen(event->sensor_id, QK_SENSOR_ID_MAX) == QK_SENSOR_ID_MAX) {
        return QK_ERR_RANGE;
    }

    cJSON *root = cJSON_CreateObject();
    if (root == nullptr) {
        return QK_ERR_ALLOC;
    }

    // どれか一つでも追加に失敗したら確保失敗として扱う。
    bool ok =
        cJSON_AddStringToObject(root, "sensor_id", event->sensor_id) != nullptr &&
        cJSON_AddNumberToObject(root, "timestamp_ms", (double)event->timestamp_ms) != nullptr &&
        cJSON_AddNumberToObject(root, "pga", event->pga) != nullptr &&
        cJSON_AddNumberToObject(root, "sta_lta_ratio", event->sta_lta_ratio) != nullptr &&
        cJSON_AddNumberToObject(root, "magnitude_est", event->magnitude_est) != nullptr &&
        cJSON_AddNumberToObject(root, "severity", (double)event->severity) != nullptr;
    if (!ok) {
        cJSON_Delete(root);
        return QK_ERR_ALLOC;
    }

    char *text = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (text == nullptr) {
        return QK_ERR_ALLOC;
    }

    *out = text; // cJSON が malloc したものを呼び出し側が free する
    *out_len = strlen(text);
    return QK_OK;
}

// JSON の数値フィールドを取り出すヘルパ。欠落・型不一致なら false。
static bool read_number(const cJSON *root, const char *key, double *out) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!cJSON_IsNumber(item)) {
        return false;
    }
    *out = cJSON_GetNumberValue(item);
    return true;
}

qk_status qk_event_from_json(const char *json, size_t len, qk_event *out) {
    cJSON *root = cJSON_ParseWithLength(json, len);
    if (root == nullptr) {
        return QK_ERR_PARSE;
    }

    qk_status status = QK_ERR_PARSE;
    const cJSON *sensor = cJSON_GetObjectItemCaseSensitive(root, "sensor_id");
    double timestamp = 0.0;
    double pga = 0.0;
    double ratio = 0.0;
    double magnitude = 0.0;
    double severity = 0.0;

    bool ok = cJSON_IsString(sensor) && sensor->valuestring != nullptr &&
              read_number(root, "timestamp_ms", &timestamp) && read_number(root, "pga", &pga) &&
              read_number(root, "sta_lta_ratio", &ratio) &&
              read_number(root, "magnitude_est", &magnitude) &&
              read_number(root, "severity", &severity);
    if (!ok) {
        goto done;
    }

    // センサー ID が上限を超える場合は黙って切り詰めない。切り詰めると先頭が一致する
    // 別観測点が同一視され、相関の「相異なる観測点数」判定が崩れるため、不正として拒否する。
    if (strlen(sensor->valuestring) >= QK_SENSOR_ID_MAX) {
        status = QK_ERR_RANGE;
        goto done;
    }

    qk_event event = {0};
    strncpy(event.sensor_id, sensor->valuestring, QK_SENSOR_ID_MAX - 1);
    event.sensor_id[QK_SENSOR_ID_MAX - 1] = '\0';
    event.timestamp_ms = (uint64_t)timestamp;
    event.pga = pga;
    event.sta_lta_ratio = ratio;
    event.magnitude_est = magnitude;
    // 深刻度は列挙の範囲にクランプする（不正な入力で未定義値を作らない）。
    if (severity < (double)QK_SEVERITY_INFO) {
        severity = (double)QK_SEVERITY_INFO;
    } else if (severity > (double)QK_SEVERITY_SEVERE) {
        severity = (double)QK_SEVERITY_SEVERE;
    }
    event.severity = (qk_severity)(uint8_t)severity;

    *out = event;
    status = QK_OK;

done:
    cJSON_Delete(root);
    return status;
}

// ── フレーミング（4 バイト長前置き、ビッグエンディアン）────────────

static void write_be32(uint8_t *dst, uint32_t value) {
    dst[0] = (uint8_t)((value >> 24) & 0xFFu);
    dst[1] = (uint8_t)((value >> 16) & 0xFFu);
    dst[2] = (uint8_t)((value >> 8) & 0xFFu);
    dst[3] = (uint8_t)(value & 0xFFu);
}

static uint32_t read_be32(const uint8_t *src) {
    return ((uint32_t)src[0] << 24) | ((uint32_t)src[1] << 16) | ((uint32_t)src[2] << 8) |
           (uint32_t)src[3];
}

qk_status qk_frame_encode(const qk_event *event, uint8_t **out, size_t *out_len) {
    char *json = nullptr;
    size_t payload_len = 0;
    qk_status status = qk_event_to_json(event, &json, &payload_len);
    if (status != QK_OK) {
        return status;
    }

    if (payload_len > QK_FRAME_MAX_PAYLOAD) {
        free(json);
        return QK_ERR_RANGE;
    }

    // 総バイト数 = ヘッダ + ペイロード。C23 のチェック付き加算で
    // 整数オーバーフローを検出する（長さ計算は脆弱性になりやすい）。
    size_t total = 0;
    if (ckd_add(&total, (size_t)QK_FRAME_HEADER_LEN, payload_len)) {
        free(json);
        return QK_ERR_RANGE;
    }

    uint8_t *frame = malloc(total);
    if (frame == nullptr) {
        free(json);
        return QK_ERR_ALLOC;
    }
    write_be32(frame, (uint32_t)payload_len);
    memcpy(frame + QK_FRAME_HEADER_LEN, json, payload_len);
    free(json);

    *out = frame;
    *out_len = total;
    return QK_OK;
}

qk_status qk_frame_decode(const uint8_t *buf, size_t len, qk_event *out, size_t *consumed) {
    if (len < QK_FRAME_HEADER_LEN) {
        return QK_ERR_INCOMPLETE; // 長さ前置きすら届いていない
    }

    const uint32_t payload_len = read_be32(buf);
    if (payload_len > QK_FRAME_MAX_PAYLOAD) {
        return QK_ERR_RANGE; // 過大な長さ前置きは拒否
    }

    size_t total = 0;
    if (ckd_add(&total, (size_t)QK_FRAME_HEADER_LEN, (size_t)payload_len)) {
        return QK_ERR_RANGE;
    }
    if (len < total) {
        return QK_ERR_INCOMPLETE; // ペイロードがまだ全部届いていない
    }

    qk_status status =
        qk_event_from_json((const char *)(buf + QK_FRAME_HEADER_LEN), payload_len, out);
    // この時点でフレーム境界（total バイト）は確定している。ペイロードが不正でも
    // consumed を書いておけば、呼び出し側はその 1 フレームだけ捨てて次へ進める
    // （壊れた 1 フレームでストリーム全体が詰まるのを防ぐ）。*out は成功時のみ有効。
    *consumed = total;
    return status;
}
