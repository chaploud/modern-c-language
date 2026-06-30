#ifndef QUAKE_DETECTOR_H
#define QUAKE_DETECTOR_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// STA/LTA（短期平均/長期平均）地震トリガー検知器。
//
// 入力サンプルの特性関数（振幅の二乗 = エネルギー）について、
// 短期窓の平均 STA と長期窓の平均 LTA の比 STA/LTA を監視する。
// 比がトリガー閾値を超えたら発報状態に入り、デトリガー閾値を
// 下回ったら抜ける（ヒステリシス）。

typedef struct qk_detector qk_detector;

typedef struct qk_detector_config {
    size_t sta_window;      // 短期窓のサンプル数（> 0）
    size_t lta_window;      // 長期窓のサンプル数（> sta_window）
    double trigger_ratio;   // 発報する STA/LTA 比（例: 4.0）
    double detrigger_ratio; // 発報解除する STA/LTA 比（例: 1.5）
} qk_detector_config;

typedef struct qk_detector_result {
    double sta;     // 短期平均（特性関数ベース）
    double lta;     // 長期平均（特性関数ベース）
    double ratio;   // STA/LTA。LTA が 0 のときは 0.0
    bool triggered; // 現在発報状態か
    bool onset;     // このサンプルで「未発報→発報」へ遷移したか
} qk_detector_result;

// 検知器を生成する。次のいずれかで設定が不正なら nullptr を返す:
//   - sta_window == 0、または lta_window <= sta_window
//   - trigger_ratio <= 0、または detrigger_ratio <= 0
//   - detrigger_ratio > trigger_ratio（ヒステリシスが成り立たない）
[[nodiscard]] qk_detector *qk_detector_create(qk_detector_config config);

void qk_detector_destroy(qk_detector *detector);

// 1 サンプルを投入して現在の状態を返す。
// LTA 窓が満ちるまで（ウォームアップ中）は triggered=false を返す。
qk_detector_result qk_detector_process(qk_detector *detector, double sample);

// 内部状態（窓・発報状態）を初期化する。
void qk_detector_reset(qk_detector *detector);

#ifdef __cplusplus
}
#endif

#endif // QUAKE_DETECTOR_H
