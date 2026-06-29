#ifndef QUAKE_CORRELATOR_H
#define QUAKE_CORRELATOR_H

#include <stddef.h>
#include <stdint.h>

#include "quake/event.h"

#ifdef __cplusplus
extern "C" {
#endif

// 広域相関判定。
// スライディング時間窓のうちに発報した「相異なる観測点」の数を数え、
// 閾値に達したら広域アラートとみなす。単一観測点の誤報を抑える。

typedef struct qk_correlator qk_correlator;

typedef struct qk_correlator_config {
    size_t min_sensors;  // アラートに必要な相異なる観測点数（> 0、例: 3）
    uint64_t window_ms;  // 相関を取る時間窓（ミリ秒、例: 5000）
} qk_correlator_config;

// 相関器を生成する。設定が不正なら nullptr。
[[nodiscard]] qk_correlator *qk_correlator_create(qk_correlator_config config);

void qk_correlator_destroy(qk_correlator *correlator);

// イベントを投入する。
// 直近 window_ms 以内の相異なる観測点数が min_sensors 以上になったら true を返す
// （= このイベントで広域アラート条件を満たした、またはすでに満たしている）。
// out_sensor_count が非 nullptr なら、窓内の相異なる観測点数を書き込む。
bool qk_correlator_add(qk_correlator *correlator, const qk_event *event, size_t *out_sensor_count);

#ifdef __cplusplus
}
#endif

#endif  // QUAKE_CORRELATOR_H
