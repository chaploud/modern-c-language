#ifndef QUAKE_EVENT_H
#define QUAKE_EVENT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// センサー ID の最大長（終端 NUL 含む）。プロトコルの固定上限。
#define QK_SENSOR_ID_MAX 32

// 揺れの深刻度。C23 の「固定下地型を持つ列挙」で 1 バイト表現を固定する
// （プロトコル上のサイズを安定させるため）。
typedef enum qk_severity : uint8_t {
    QK_SEVERITY_INFO = 0,
    QK_SEVERITY_MINOR = 1,
    QK_SEVERITY_MODERATE = 2,
    QK_SEVERITY_SEVERE = 3,
} qk_severity;

// 1 観測点の地震検知イベント。状態を持たない純粋な値型なので構造体を公開する。
typedef struct qk_event {
    char sensor_id[QK_SENSOR_ID_MAX]; // 観測点 ID（NUL 終端）
    uint64_t timestamp_ms;            // 検知時刻（UNIX エポックからのミリ秒）
    double pga;                       // 最大地動加速度 PGA（m/s^2）
    double sta_lta_ratio;             // 発報時の STA/LTA 比
    double magnitude_est;             // 簡易マグニチュード推定
    qk_severity severity;             // PGA から導いた深刻度
} qk_event;

// PGA（m/s^2）から深刻度を分類する。
[[nodiscard]] qk_severity qk_classify(double pga);

// PGA から簡易的な局所マグニチュードを推定する（題材用の概算式）。
[[nodiscard]] double qk_estimate_magnitude(double pga);

// 深刻度の表示名（英語の安定したラベル）を返す。
[[nodiscard]] const char *qk_severity_name(qk_severity severity);

// sensor_id を安全に設定する（QK_SENSOR_ID_MAX-1 文字へ切り詰め、必ず NUL 終端）。
// qk_event は値型なので手でフィールドを埋められるが、その場合 NUL 終端は呼び出し側の
// 責任になる。終端されていない sensor_id はシリアライズ時に境界外読み取りを招くため、
// このセッター経由で設定するのが安全。
void qk_event_set_sensor_id(qk_event *event, const char *id);

#ifdef __cplusplus
}
#endif

#endif // QUAKE_EVENT_H
