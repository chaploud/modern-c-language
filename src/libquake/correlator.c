#include "quake/correlator.h"

#include <stdlib.h>
#include <string.h>

// 窓内に保持する 1 発報の記録（センサー ID と時刻だけで十分）。
typedef struct {
    char sensor_id[QK_SENSOR_ID_MAX];
    uint64_t timestamp_ms;
} entry;

struct qk_correlator {
    qk_correlator_config config;
    entry *entries;
    size_t count;
    size_t capacity;
    uint64_t max_ts;  // これまでに観測した最大時刻（窓の基準）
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
    c->max_ts = 0;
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

// 窓の下限より古い記録を取り除く（配列を前詰めで圧縮）。
static void prune(qk_correlator *c) {
    const uint64_t cutoff =
        c->max_ts > c->config.window_ms ? c->max_ts - c->config.window_ms : 0;
    size_t w = 0;
    for (size_t r = 0; r < c->count; r++) {
        if (c->entries[r].timestamp_ms >= cutoff) {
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

bool qk_correlator_add(qk_correlator *correlator, const qk_event *event, size_t *out_sensor_count) {
    if (event->timestamp_ms > correlator->max_ts) {
        correlator->max_ts = event->timestamp_ms;
    }

    if (ensure_capacity(correlator)) {
        entry *slot = &correlator->entries[correlator->count];
        memcpy(slot->sensor_id, event->sensor_id, QK_SENSOR_ID_MAX);
        slot->sensor_id[QK_SENSOR_ID_MAX - 1] = '\0';  // 終端を保証
        slot->timestamp_ms = event->timestamp_ms;
        correlator->count++;
    }
    // 確保に失敗した場合でも既存の記録だけで判定を続ける（黙って状態を壊さない）。

    prune(correlator);

    const size_t distinct = distinct_sensors(correlator);
    if (out_sensor_count != nullptr) {
        *out_sensor_count = distinct;
    }
    return distinct >= correlator->config.min_sensors;
}
