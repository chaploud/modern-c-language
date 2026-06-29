#include "quake/detector.h"

#include <stdlib.h>

#include "quake/ring_buffer.h"

struct qk_detector {
    qk_detector_config config;
    qk_ring_buffer *sta;  // 短期窓（特性関数の値を保持）
    qk_ring_buffer *lta;  // 長期窓
    bool triggered;       // 現在発報状態か
};

qk_detector *qk_detector_create(qk_detector_config config) {
    bool valid = config.sta_window > 0 && config.lta_window > config.sta_window &&
                 config.trigger_ratio > 0.0 && config.detrigger_ratio > 0.0 &&
                 config.detrigger_ratio <= config.trigger_ratio;
    if (!valid) {
        return nullptr;
    }

    qk_detector *d = malloc(sizeof *d);
    if (d == nullptr) {
        return nullptr;
    }
    d->config = config;
    d->triggered = false;
    d->sta = qk_ring_buffer_create(config.sta_window);
    d->lta = qk_ring_buffer_create(config.lta_window);
    if (d->sta == nullptr || d->lta == nullptr) {
        qk_detector_destroy(d);
        return nullptr;
    }
    return d;
}

void qk_detector_destroy(qk_detector *detector) {
    if (detector == nullptr) {
        return;
    }
    qk_ring_buffer_destroy(detector->sta);
    qk_ring_buffer_destroy(detector->lta);
    free(detector);
}

qk_detector_result qk_detector_process(qk_detector *detector, double sample) {
    // 特性関数: 振幅の二乗（エネルギー）。符号に依らず揺れの大きさを捉える。
    const double cf = sample * sample;
    qk_ring_buffer_push(detector->sta, cf);
    qk_ring_buffer_push(detector->lta, cf);

    const double sta_mean = qk_ring_buffer_mean(detector->sta);
    const double lta_mean = qk_ring_buffer_mean(detector->lta);

    qk_detector_result result = {
        .sta = sta_mean,
        .lta = lta_mean,
        .ratio = 0.0,
        .triggered = detector->triggered,
        .onset = false,
    };

    // LTA 窓が満ちるまでは背景レベルが定まらないので判定しない（ウォームアップ）。
    const bool warmed = qk_ring_buffer_full(detector->lta);
    if (!warmed || lta_mean <= 0.0) {
        return result;
    }

    const double ratio = sta_mean / lta_mean;
    result.ratio = ratio;

    if (!detector->triggered) {
        if (ratio >= detector->config.trigger_ratio) {
            detector->triggered = true;
            result.triggered = true;
            result.onset = true;  // 未発報→発報の遷移点
        }
    } else if (ratio <= detector->config.detrigger_ratio) {
        detector->triggered = false;
        result.triggered = false;
    }
    return result;
}

void qk_detector_reset(qk_detector *detector) {
    qk_ring_buffer_clear(detector->sta);
    qk_ring_buffer_clear(detector->lta);
    detector->triggered = false;
}
