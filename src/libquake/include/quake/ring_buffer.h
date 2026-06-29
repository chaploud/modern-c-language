#ifndef QUAKE_RING_BUFFER_H
#define QUAKE_RING_BUFFER_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// 固定容量のリングバッファ（double サンプル用）。
// 満杯のとき push すると最古の要素を上書きする。
// ランニング合計を内部に保持するため sum/mean は O(1)。
//
// 不透明型: 構造体の定義は ring_buffer.c に隠す（カプセル化）。
typedef struct qk_ring_buffer qk_ring_buffer;

// 容量 capacity の空バッファを確保する。capacity が 0 か確保失敗なら nullptr。
[[nodiscard]] qk_ring_buffer *qk_ring_buffer_create(size_t capacity);

void qk_ring_buffer_destroy(qk_ring_buffer *rb);

// 値を追加する。満杯なら最古を上書きする。
void qk_ring_buffer_push(qk_ring_buffer *rb, double value);

// 現在の要素数（0..capacity）。
[[nodiscard]] size_t qk_ring_buffer_size(const qk_ring_buffer *rb);

[[nodiscard]] size_t qk_ring_buffer_capacity(const qk_ring_buffer *rb);

[[nodiscard]] bool qk_ring_buffer_full(const qk_ring_buffer *rb);

// 保持している全要素の合計（空なら 0.0）。
[[nodiscard]] double qk_ring_buffer_sum(const qk_ring_buffer *rb);

// 保持している全要素の平均（空なら 0.0）。
[[nodiscard]] double qk_ring_buffer_mean(const qk_ring_buffer *rb);

void qk_ring_buffer_clear(qk_ring_buffer *rb);

#ifdef __cplusplus
}
#endif

#endif  // QUAKE_RING_BUFFER_H
