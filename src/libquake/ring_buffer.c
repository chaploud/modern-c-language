#include "quake/ring_buffer.h"

#include <stdlib.h>

struct qk_ring_buffer {
    double *data;
    size_t capacity;
    size_t count;  // 現在の要素数（0..capacity）
    size_t head;   // 次に書き込む位置（最古の次）
    double sum;    // 保持要素のランニング合計
};

qk_ring_buffer *qk_ring_buffer_create(size_t capacity) {
    if (capacity == 0) {
        return nullptr;
    }
    qk_ring_buffer *rb = malloc(sizeof *rb);
    if (rb == nullptr) {
        return nullptr;
    }
    rb->data = malloc(capacity * sizeof *rb->data);
    if (rb->data == nullptr) {
        free(rb);
        return nullptr;
    }
    rb->capacity = capacity;
    rb->count = 0;
    rb->head = 0;
    rb->sum = 0.0;
    return rb;
}

void qk_ring_buffer_destroy(qk_ring_buffer *rb) {
    if (rb == nullptr) {
        return;
    }
    free(rb->data);
    free(rb);
}

void qk_ring_buffer_push(qk_ring_buffer *rb, double value) {
    if (rb->count == rb->capacity) {
        // 満杯: 上書きされる最古の値を合計から差し引く。
        rb->sum -= rb->data[rb->head];
    } else {
        rb->count++;
    }
    rb->data[rb->head] = value;
    rb->sum += value;
    rb->head = (rb->head + 1) % rb->capacity;
}

size_t qk_ring_buffer_size(const qk_ring_buffer *rb) {
    return rb->count;
}

size_t qk_ring_buffer_capacity(const qk_ring_buffer *rb) {
    return rb->capacity;
}

bool qk_ring_buffer_full(const qk_ring_buffer *rb) {
    return rb->count == rb->capacity;
}

double qk_ring_buffer_sum(const qk_ring_buffer *rb) {
    return rb->sum;
}

double qk_ring_buffer_mean(const qk_ring_buffer *rb) {
    if (rb->count == 0) {
        return 0.0;
    }
    return rb->sum / (double)rb->count;
}

void qk_ring_buffer_clear(qk_ring_buffer *rb) {
    rb->count = 0;
    rb->head = 0;
    rb->sum = 0.0;
}
