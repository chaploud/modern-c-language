// quake-edge: 模擬センサーを読み、STA/LTA で揺れを検知し、
// 検知イベントを長さ前置き JSON フレームで中央サーバーへ送る。

#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <quake/quake.h>

#include "net.h"

typedef struct {
    const char *host;
    uint16_t port;
    const char *sensor_id;
    double duration_seconds;
    double sample_rate_hz;
    uint64_t seed;
    bool inject; // 地震波を注入するか（デモ用）
} edge_options;

static edge_options default_options(void) {
    return (edge_options){
        .host = "127.0.0.1",
        .port = 9000,
        .sensor_id = "EDGE-00",
        .duration_seconds = 30.0,
        .sample_rate_hz = 100.0,
        .seed = 1,
        .inject = false,
    };
}

static void print_usage(const char *prog) {
    (void)fprintf(stderr,
                  "使い方: %s [オプション]\n"
                  "  --host <addr>          接続先ホスト（既定 127.0.0.1）\n"
                  "  --port <port>          接続先ポート（既定 9000）\n"
                  "  --sensor-id <id>       観測点 ID（既定 EDGE-00）\n"
                  "  --duration <sec>       計測秒数（既定 30）\n"
                  "  --sample-rate <hz>     サンプリング周波数（既定 100）\n"
                  "  --seed <n>             乱数シード（既定 1）\n"
                  "  --inject               地震波を注入する（デモ用）\n"
                  "  --help                 このヘルプ\n",
                  prog);
}

// 引数を解析する。解析できたら true、--help やエラーなら false（exit_code を設定）。
static bool parse_args(int argc, char **argv, edge_options *opts, int *exit_code) {
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        const bool has_next = i + 1 < argc;
        if (strcmp(arg, "--help") == 0) {
            print_usage(argv[0]);
            *exit_code = 0;
            return false;
        } else if (strcmp(arg, "--inject") == 0) {
            opts->inject = true;
        } else if (strcmp(arg, "--host") == 0 && has_next) {
            opts->host = argv[++i];
        } else if (strcmp(arg, "--port") == 0 && has_next) {
            opts->port = (uint16_t)strtoul(argv[++i], nullptr, 10);
        } else if (strcmp(arg, "--sensor-id") == 0 && has_next) {
            opts->sensor_id = argv[++i];
        } else if (strcmp(arg, "--duration") == 0 && has_next) {
            opts->duration_seconds = strtod(argv[++i], nullptr);
        } else if (strcmp(arg, "--sample-rate") == 0 && has_next) {
            opts->sample_rate_hz = strtod(argv[++i], nullptr);
        } else if (strcmp(arg, "--seed") == 0 && has_next) {
            opts->seed = strtoull(argv[++i], nullptr, 10);
        } else {
            (void)fprintf(stderr, "不明な引数: %s\n", arg);
            print_usage(argv[0]);
            *exit_code = 2;
            return false;
        }
    }
    return true;
}

// 現在時刻（UNIX エポックからのミリ秒）。
static uint64_t wall_clock_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_REALTIME, &ts) != 0) {
        return 0; // 失敗時は未初期化の ts を読まない
    }
    return ((uint64_t)ts.tv_sec * 1000u) + (uint64_t)(ts.tv_nsec / 1'000'000);
}

// 検知イベントを 1 フレームにエンコードして送る。成功で 0。
static int send_event(int fd, const qk_event *event) {
    uint8_t *frame = nullptr;
    size_t frame_len = 0;
    if (qk_frame_encode(event, &frame, &frame_len) != QK_OK) {
        (void)fprintf(stderr, "フレームのエンコードに失敗\n");
        return -1;
    }
    int rc = net_send_all(fd, frame, frame_len);
    free(frame);
    return rc;
}

int main(int argc, char **argv) {
    edge_options opts = default_options();
    int exit_code = 0;
    if (!parse_args(argc, argv, &opts, &exit_code)) {
        return exit_code;
    }

    if (opts.duration_seconds <= 0.0 || opts.sample_rate_hz <= 0.0) {
        (void)fprintf(stderr, "duration と sample-rate は正の値が必要です\n");
        return 2;
    }

    // 切断済みソケットへの送信で SIGPIPE に殺されないようにする。
    signal(SIGPIPE, SIG_IGN);

    const size_t total_samples = (size_t)(opts.duration_seconds * opts.sample_rate_hz);

    // STA=0.5 秒、LTA=10 秒相当の窓。
    qk_detector_config det_cfg = {
        .sta_window = (size_t)(0.5 * opts.sample_rate_hz),
        .lta_window = (size_t)(10.0 * opts.sample_rate_hz),
        .trigger_ratio = 4.0,
        .detrigger_ratio = 1.5,
    };
    qk_detector *detector = qk_detector_create(det_cfg);

    // 地震波は LTA のウォームアップ完了後（+2 秒の余裕）から始める。
    // ウォームアップ中に始めると背景平均(LTA)が汚れて比が上がらないため。
    const size_t onset = det_cfg.lta_window + (size_t)(2.0 * opts.sample_rate_hz);
    qk_sensor_sim_config sim_cfg = {
        .seed = opts.seed,
        .sample_rate_hz = opts.sample_rate_hz,
        .noise_amplitude = 0.01,
        .quake_amplitude = opts.inject ? 3.0 : 0.0,
        .quake_frequency = 5.0,
        .quake_onset_sample = onset,
        .quake_decay = 0.999,
    };
    qk_sensor_sim *sim = qk_sensor_sim_create(sim_cfg);

    if (sim == nullptr || detector == nullptr) {
        (void)fprintf(stderr, "初期化に失敗\n");
        qk_sensor_sim_destroy(sim);
        qk_detector_destroy(detector);
        return 1;
    }

    int fd = net_connect(opts.host, opts.port);
    if (fd < 0) {
        (void)fprintf(stderr, "%s:%u へ接続できません\n", opts.host, opts.port);
        qk_sensor_sim_destroy(sim);
        qk_detector_destroy(detector);
        return 1;
    }
    (void)fprintf(stderr, "[%s] %s:%u へ接続。%zu サンプルを処理します\n", opts.sensor_id,
                  opts.host, opts.port, total_samples);

    const uint64_t base_ms = wall_clock_ms();
    double peak = 0.0; // 減衰させながら最近のピーク加速度を追う
    int events_sent = 0;

    for (size_t i = 0; i < total_samples; i++) {
        const double sample = qk_sensor_sim_next(sim);
        const double mag = fabs(sample);
        peak = mag > peak * 0.99 ? mag : peak * 0.99;

        const qk_detector_result r = qk_detector_process(detector, sample);
        if (!r.onset) {
            continue;
        }

        qk_event event = {0};
        qk_event_set_sensor_id(&event, opts.sensor_id);
        event.timestamp_ms = base_ms + qk_sensor_sim_elapsed_ms(sim);
        event.pga = peak;
        event.sta_lta_ratio = r.ratio;
        event.magnitude_est = qk_estimate_magnitude(peak);
        event.severity = qk_classify(peak);

        if (send_event(fd, &event) != 0) {
            (void)fprintf(stderr, "[%s] 送信に失敗。終了します\n", opts.sensor_id);
            break;
        }
        events_sent++;
        (void)fprintf(stderr, "[%s] 発報 ratio=%.1f PGA=%.3f M=%.1f 深刻度=%s\n", opts.sensor_id,
                      r.ratio, event.pga, event.magnitude_est, qk_severity_name(event.severity));
    }

    (void)fprintf(stderr, "[%s] 完了。送信イベント数=%d\n", opts.sensor_id, events_sent);

    net_close(fd);
    qk_detector_destroy(detector);
    qk_sensor_sim_destroy(sim);
    return 0;
}
