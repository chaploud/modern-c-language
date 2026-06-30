#include "quake/event.h"

#include <math.h>
#include <string.h>

qk_severity qk_classify(double pga) {
    // PGA（m/s^2）の閾値。地震動強度の境界をおおまかに模した題材用の値。
    constexpr double minor_threshold = 0.25;
    constexpr double moderate_threshold = 0.80;
    constexpr double severe_threshold = 2.50;

    if (pga < minor_threshold) {
        return QK_SEVERITY_INFO;
    }
    if (pga < moderate_threshold) {
        return QK_SEVERITY_MINOR;
    }
    if (pga < severe_threshold) {
        return QK_SEVERITY_MODERATE;
    }
    return QK_SEVERITY_SEVERE;
}

double qk_estimate_magnitude(double pga) {
    // 題材用の概算式。PGA に対して単調増加するだけの簡易マッピングであり、
    // 実際の地震学的なマグニチュード推定ではない。
    if (pga <= 0.0) {
        return 0.0;
    }
    constexpr double scale = 2.0;
    constexpr double offset = 3.0;
    return (scale * log10(pga + 1.0)) + offset;
}

void qk_event_set_sensor_id(qk_event *event, const char *id) {
    strncpy(event->sensor_id, id, QK_SENSOR_ID_MAX - 1);
    event->sensor_id[QK_SENSOR_ID_MAX - 1] = '\0';
}

const char *qk_severity_name(qk_severity severity) {
    switch (severity) {
    case QK_SEVERITY_INFO:
        return "INFO";
    case QK_SEVERITY_MINOR:
        return "MINOR";
    case QK_SEVERITY_MODERATE:
        return "MODERATE";
    case QK_SEVERITY_SEVERE:
        return "SEVERE";
    }
    return "UNKNOWN";
}
