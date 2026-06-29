#ifndef QUAKE_SENSOR_SIM_H
#define QUAKE_SENSOR_SIM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// 加速度センサーの模擬信号源。
// 背景ノイズに、指定サンプルから始まる減衰正弦波（地震波）を重畳する。
// 内部の擬似乱数は決定論的（xorshift）なので、同じ seed なら再現可能
// （テストで再現性が要るため）。

typedef struct qk_sensor_sim qk_sensor_sim;

typedef struct qk_sensor_sim_config {
    uint64_t seed;             // 擬似乱数シード（0 は内部で 1 に補正）
    double sample_rate_hz;     // サンプリング周波数（> 0、例: 100.0）
    double noise_amplitude;    // 背景ノイズ振幅（m/s^2、例: 0.01）
    double quake_amplitude;    // 地震波のピーク振幅（m/s^2、例: 2.0）
    double quake_frequency;    // 地震波の周波数（Hz、例: 5.0）
    size_t quake_onset_sample; // 地震波が始まるサンプル番号
    double quake_decay;        // 減衰係数（1 サンプルあたりの倍率、例: 0.999）
} qk_sensor_sim_config;

[[nodiscard]] qk_sensor_sim *qk_sensor_sim_create(qk_sensor_sim_config config);

void qk_sensor_sim_destroy(qk_sensor_sim *sim);

// 次の加速度サンプル（m/s^2）を返す。内部のサンプルカウンタを 1 進める。
double qk_sensor_sim_next(qk_sensor_sim *sim);

// 現在のサンプルカウンタに対応する経過時刻（ミリ秒）を返す。
[[nodiscard]] uint64_t qk_sensor_sim_elapsed_ms(const qk_sensor_sim *sim);

#ifdef __cplusplus
}
#endif

#endif // QUAKE_SENSOR_SIM_H
