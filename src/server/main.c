// quake-server: 複数のエッジノードから検知イベントを受信し、
// スライディング時間窓で相関を取り、広域アラートを上げる。
// poll() で複数接続を 1 スレッドで多重化する。

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include <quake/quake.h>

#include "net.h"

#define MAX_CLIENTS 64
// 1 フレームの最大長 + 余裕。これ未満で復号が進まなければ不正とみなす。
#define CLIENT_BUF_CAP (QK_FRAME_HEADER_LEN + QK_FRAME_MAX_PAYLOAD + 16u)

typedef struct {
    uint8_t *buf;
    size_t len;
} client_state;

static volatile sig_atomic_t g_stop = 0;

static void on_signal([[maybe_unused]] int sig) {
    g_stop = 1;
}

typedef struct {
    uint16_t port;
    size_t min_sensors;
    uint64_t window_ms;
} server_options;

static server_options default_options(void) {
    return (server_options){.port = 9000, .min_sensors = 3, .window_ms = 5000};
}

static bool parse_args(int argc, char **argv, server_options *opts, int *exit_code) {
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        const bool has_next = i + 1 < argc;
        if (strcmp(arg, "--help") == 0) {
            (void)fprintf(stderr, "使い方: %s [--port N] [--min-sensors N] [--window-ms N]\n",
                          argv[0]);
            *exit_code = 0;
            return false;
        } else if (strcmp(arg, "--port") == 0 && has_next) {
            opts->port = (uint16_t)strtoul(argv[++i], nullptr, 10);
        } else if (strcmp(arg, "--min-sensors") == 0 && has_next) {
            opts->min_sensors = (size_t)strtoull(argv[++i], nullptr, 10);
        } else if (strcmp(arg, "--window-ms") == 0 && has_next) {
            opts->window_ms = strtoull(argv[++i], nullptr, 10);
        } else {
            (void)fprintf(stderr, "不明な引数: %s\n", arg);
            *exit_code = 2;
            return false;
        }
    }
    return true;
}

// 相関の窓基準に使うサーバー側の単調時計（ミリ秒）。
// 壁時計のステップに影響されないよう CLOCK_MONOTONIC を使う。
static uint64_t monotonic_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return ((uint64_t)ts.tv_sec * 1000u) + (uint64_t)(ts.tv_nsec / 1'000'000);
}

// 受信したイベントを処理する。相関で広域アラート条件を満たしたら true。
static bool handle_event(qk_correlator *correlator, const qk_event *ev) {
    size_t sensors = 0;
    // 窓の基準はイベント自身の timestamp ではなくサーバーの受信時刻を使う。
    bool alert = qk_correlator_add(correlator, ev, monotonic_ms(), &sensors);
    (void)fprintf(stderr, "受信 [%s] PGA=%.3f M=%.1f 深刻度=%s（窓内観測点数=%zu）\n",
                  ev->sensor_id, ev->pga, ev->magnitude_est, qk_severity_name(ev->severity),
                  sensors);
    return alert;
}

int main(int argc, char **argv) {
    server_options opts = default_options();
    int exit_code = 0;
    if (!parse_args(argc, argv, &opts, &exit_code)) {
        return exit_code;
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGPIPE, SIG_IGN);

    qk_correlator *correlator = qk_correlator_create(
        (qk_correlator_config){.min_sensors = opts.min_sensors, .window_ms = opts.window_ms});
    if (correlator == nullptr) {
        (void)fprintf(stderr, "相関器の初期化に失敗\n");
        return 1;
    }

    int listen_fd = net_listen(opts.port, 16);
    if (listen_fd < 0) {
        (void)fprintf(stderr, "ポート %u を待ち受けできません\n", opts.port);
        qk_correlator_destroy(correlator);
        return 1;
    }
    (void)fprintf(stderr, "ポート %u で待ち受け中。広域アラート条件: %zu 観測点 / %llu ms\n",
                  opts.port, opts.min_sensors, (unsigned long long)opts.window_ms);

    // index 0 は待ち受けソケット。1.. がクライアント。
    struct pollfd pfds[MAX_CLIENTS + 1];
    client_state clients[MAX_CLIENTS + 1] = {0};
    pfds[0] = (struct pollfd){.fd = listen_fd, .events = POLLIN};
    nfds_t nfds = 1;
    bool alert_active = false;

    while (g_stop == 0) {
        int ready = poll(pfds, nfds, 1000);
        if (ready < 0) {
            if (errno == EINTR) {
                continue; // シグナルで中断されたら再試行
            }
            break;
        }

        // 新規接続の受け入れ。
        if (pfds[0].revents & POLLIN) {
            int cfd = accept(listen_fd, nullptr, nullptr);
            if (cfd < 0) {
                // 一時的・想定内のもの以外はログする。fd 枯渇(EMFILE/ENFILE)では
                // poll が listen fd の POLLIN を返し続けてビジーループになりうるので、
                // 原因を残せるようにしておく。
                if (errno != EINTR && errno != ECONNABORTED && errno != EAGAIN &&
                    errno != EWOULDBLOCK) {
                    (void)fprintf(stderr, "accept 失敗: %s\n", strerror(errno));
                }
            } else if (nfds <= MAX_CLIENTS) {
                uint8_t *buf = malloc(CLIENT_BUF_CAP);
                if (buf != nullptr) {
                    pfds[nfds] = (struct pollfd){.fd = cfd, .events = POLLIN};
                    clients[nfds] = (client_state){.buf = buf, .len = 0};
                    nfds++;
                    (void)fprintf(stderr, "クライアント接続（接続数=%lu）\n",
                                  (unsigned long)(nfds - 1));
                } else {
                    (void)close(cfd);
                }
            } else {
                (void)close(cfd); // 上限に達したら受け入れない
            }
        }

        // 各クライアントの受信処理。i は条件によって進めないので while で回す。
        nfds_t i = 1;
        while (i < nfds) {
            const short re = pfds[i].revents;
            bool drop = false;

            if (re & POLLIN) {
                client_state *cs = &clients[i];
                ssize_t k = recv(pfds[i].fd, cs->buf + cs->len, CLIENT_BUF_CAP - cs->len, 0);
                if (k <= 0) {
                    drop = true; // 切断またはエラー
                } else {
                    cs->len += (size_t)k;

                    // 溜まったバイト列から取れるだけフレームを取り出す。
                    size_t off = 0;
                    while (!drop) {
                        qk_event ev;
                        size_t consumed = 0;
                        qk_status st =
                            qk_frame_decode(cs->buf + off, cs->len - off, &ev, &consumed);
                        if (st == QK_OK) {
                            bool alert = handle_event(correlator, &ev);
                            if (alert && !alert_active) {
                                alert_active = true;
                                (void)fprintf(stderr,
                                              "*** 広域アラート: 複数観測点が同時に発報 ***\n");
                            } else if (!alert) {
                                alert_active = false;
                            }
                            off += consumed;
                        } else if (st == QK_ERR_INCOMPLETE) {
                            break; // 続きの到着待ち
                        } else if (st == QK_ERR_PARSE && consumed > 0) {
                            // フレーム境界は確定しているので、壊れた 1 フレームだけ捨てて
                            // 次へ進む（接続全体は落とさない）。
                            (void)fprintf(stderr, "壊れたフレームをスキップ（%zu バイト）\n",
                                          consumed);
                            off += consumed;
                        } else {
                            drop = true; // 境界を復元できない異常（長さ過大など）は接続を落とす
                        }
                    }

                    // 消費済みを取り除いて前詰めする。
                    if (off > 0) {
                        memmove(cs->buf, cs->buf + off, cs->len - off);
                        cs->len -= off;
                    }
                    // バッファ満杯なのに 1 フレームも取れない＝不正。
                    if (cs->len == CLIENT_BUF_CAP) {
                        drop = true;
                    }
                }
            }
            if (re & (POLLERR | POLLHUP | POLLNVAL)) {
                drop = true;
            }

            if (drop) {
                (void)close(pfds[i].fd);
                free(clients[i].buf);
                // 末尾の要素を詰めて削除（i は進めず再処理）。
                pfds[i] = pfds[nfds - 1];
                clients[i] = clients[nfds - 1];
                nfds--;
                (void)fprintf(stderr, "クライアント切断（接続数=%lu）\n",
                              (unsigned long)(nfds - 1));
            } else {
                i++;
            }
        }
    }

    (void)fprintf(stderr, "\n停止します\n");
    for (nfds_t i = 1; i < nfds; i++) {
        (void)close(pfds[i].fd);
        free(clients[i].buf);
    }
    (void)close(listen_fd);
    qk_correlator_destroy(correlator);
    return 0;
}
