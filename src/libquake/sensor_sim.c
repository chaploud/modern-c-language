#include "quake/sensor_sim.h"

#include <math.h>
#include <stdlib.h>

// M_PI は POSIX 拡張で厳格 ISO C23 では保証されないため、自前で定義する。
static constexpr double k_pi = 3.14159265358979323846;

struct qk_sensor_sim {
    qk_sensor_sim_config config;
    uint64_t rng_state;  // xorshift64 の状態
    size_t sample_index;  // これまでに生成したサンプル数
};

// 決定論的な擬似乱数（xorshift64）。同じ seed なら同じ列を返す。
static uint64_t xorshift64(uint64_t *state) {
    uint64_t x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *state = x;
    return x;
}

// [0, 1) の一様乱数。上位 53 ビットを使う。
static double next_unit(uint64_t *state) {
    constexpr double scale = 1.0 / 9007199254740992.0;  // 1 / 2^53
    return (double)(xorshift64(state) >> 11) * scale;
}

qk_sensor_sim *qk_sensor_sim_create(qk_sensor_sim_config config) {
    if (config.sample_rate_hz <= 0.0) {
        return nullptr;
    }
    qk_sensor_sim *sim = malloc(sizeof *sim);
    if (sim == nullptr) {
        return nullptr;
    }
    sim->config = config;
    // seed=0 だと xorshift が 0 に固定されてしまうため 1 に補正する。
    sim->rng_state = config.seed != 0 ? config.seed : 1;
    sim->sample_index = 0;
    return sim;
}

void qk_sensor_sim_destroy(qk_sensor_sim *sim) {
    free(sim);
}

double qk_sensor_sim_next(qk_sensor_sim *sim) {
    const qk_sensor_sim_config *c = &sim->config;
    const size_t n = sim->sample_index;

    // 背景ノイズ: [-noise, noise] の一様乱数。
    const double u = next_unit(&sim->rng_state);
    double value = (2.0 * u - 1.0) * c->noise_amplitude;

    // 地震波: onset 以降、減衰する正弦波を重畳する。
    if (n >= c->quake_onset_sample) {
        const size_t k = n - c->quake_onset_sample;
        const double t = (double)k / c->sample_rate_hz;
        const double envelope = c->quake_amplitude * pow(c->quake_decay, (double)k);
        value += envelope * sin(2.0 * k_pi * c->quake_frequency * t);
    }

    sim->sample_index++;
    return value;
}

uint64_t qk_sensor_sim_elapsed_ms(const qk_sensor_sim *sim) {
    const double ms = (double)sim->sample_index * 1000.0 / sim->config.sample_rate_hz;
    return (uint64_t)ms;
}
