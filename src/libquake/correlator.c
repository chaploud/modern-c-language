#include "quake/correlator.h"

#include <stdlib.h>
#include <string.h>

// 窓内に保持する 1 発報の記録。
// 窓の基準にはイベント自身の timestamp ではなく「受信時刻 recv_ms」を使う。
// timestamp はネットワーク越しの信頼できない入力であり、これを窓の基準にすると
// 1 件の異常な未来時刻で窓が恒久的に壊れ（広域アラートが永久に出なくなる）うるため。
typedef struct {
    char sensor_id[QK_SENSOR_ID_MAX];
    uint64_t recv_ms;
} entry;

struct qk_correlator {
    qk_correlator_config config;
    entry *entries;
    size_t count;
    size_t capacity;
};

qk_correlator *qk_correlator_create(qk_correlator_config config) {
    if (config.min_sensors == 0 || config.window_ms == 0) {
        return nullptr;
    }
    qk_correlator *c = malloc(sizeof *c);
    if (c == nullptr) {
        return nullptr;
    }
    c->config = config;
    c->entries = nullptr;
    c->count = 0;
    c->capacity = 0;
    return c;
}

void qk_correlator_destroy(qk_correlator *correlator) {
    if (correlator == nullptr) {
        return;
    }
    free(correlator->entries);
    free(correlator);
}

static bool ensure_capacity(qk_correlator *c) {
    if (c->count < c->capacity) {
        return true;
    }
    const size_t new_capacity = c->capacity == 0 ? 16 : c->capacity * 2;
    entry *grown = realloc(c->entries, new_capacity * sizeof *grown);
    if (grown == nullptr) {
        return false;
    }
    c->entries = grown;
    c->capacity = new_capacity;
    return true;
}

// 受信時刻 now_ms を基準に、窓の下限より古い記録を取り除く（配列を前詰めで圧縮）。
static void prune(qk_correlator *c, uint64_t now_ms) {
    const uint64_t cutoff = now_ms > c->config.window_ms ? now_ms - c->config.window_ms : 0;
    size_t w = 0;
    for (size_t r = 0; r < c->count; r++) {
        if (c->entries[r].recv_ms >= cutoff) {
            if (w != r) {
                c->entries[w] = c->entries[r];
            }
            w++;
        }
    }
    c->count = w;
}

// 現在保持している記録のうち、相異なるセンサー ID の数を数える。
static size_t distinct_sensors(const qk_correlator *c) {
    size_t distinct = 0;
    for (size_t i = 0; i < c->count; i++) {
        bool seen = false;
        for (size_t j = 0; j < i; j++) {
            if (strncmp(c->entries[i].sensor_id, c->entries[j].sensor_id, QK_SENSOR_ID_MAX) == 0) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            distinct++;
        }
    }
    return distinct;
}

bool qk_correlator_add(qk_correlator *correlator, const qk_event *event, uint64_t now_ms,
                       size_t *out_sensor_count) {
    // 先に容量を確保する。失敗しても既存の記録・窓の状態は一切壊さず、
    // 現状のままで判定だけ続ける（今回のイベントは取りこぼすが状態は健全なまま）。
    if (ensure_capacity(correlator)) {
        entry *slot = &correlator->entries[correlator->count];
        memcpy(slot->sensor_id, event->sensor_id, QK_SENSOR_ID_MAX);
        slot->sensor_id[QK_SENSOR_ID_MAX - 1] = '\0'; // 終端を保証
        slot->recv_ms = now_ms;
        correlator->count++;
    }

    prune(correlator, now_ms);

    const size_t distinct = distinct_sensors(correlator);
    if (out_sensor_count != nullptr) {
        *out_sensor_count = distinct;
    }
    return distinct >= correlator->config.min_sensors;
}
