#include "pcm_ring.h"
#include <stdlib.h>
#include <string.h>

int pcm_ring_init(pcm_ring *r, uint32_t capacity, uint32_t frame_bytes) {
    if (!frame_bytes || capacity < frame_bytes || capacity >= UINT32_MAX / 2 ||
        (capacity & (capacity - 1)) ||
        capacity % frame_bytes) return -1;
    r->data = malloc(capacity);
    if (!r->data) return -1;
    r->capacity = capacity;
    r->frame_bytes = frame_bytes;
    atomic_init(&r->read_pos, 0);
    atomic_init(&r->write_pos, 0);
    return 0;
}
uint32_t pcm_ring_size(const pcm_ring *r) {
    /* Only the consumer calls size/trim/pop. */
    uint32_t rd = atomic_load_explicit(&r->read_pos, memory_order_relaxed);
    uint32_t wr = atomic_load_explicit(&r->write_pos, memory_order_acquire);
    return wr - rd;
}
int pcm_ring_push(pcm_ring *r, const void *data, uint32_t n) {
    if (!data || !n || n % r->frame_bytes) return -1;
    uint32_t wr = atomic_load_explicit(&r->write_pos, memory_order_relaxed);
    uint32_t rd = atomic_load_explicit(&r->read_pos, memory_order_acquire);
    if (n > r->capacity - (wr - rd)) return 0;
    /* capacity is a power of two, so modulo indexing remains valid when the
     * monotonic 32-bit positions wrap. init's callers enforce this. */
    uint32_t off = wr % r->capacity;
    uint32_t first = n < r->capacity - off ? n : r->capacity - off;
    memcpy(r->data + off, data, first);
    memcpy(r->data, (const unsigned char *)data + first, n - first);
    atomic_store_explicit(&r->write_pos, wr + n, memory_order_release);
    return 1;
}
uint32_t pcm_ring_pop(pcm_ring *r, void *data, uint32_t n) {
    uint32_t rd = atomic_load_explicit(&r->read_pos, memory_order_relaxed);
    uint32_t wr = atomic_load_explicit(&r->write_pos, memory_order_acquire);
    if (n > wr - rd) n = wr - rd;
    n -= n % r->frame_bytes;
    uint32_t off = rd % r->capacity;
    uint32_t first = n < r->capacity - off ? n : r->capacity - off;
    memcpy(data, r->data + off, first);
    memcpy((unsigned char *)data + first, r->data, n - first);
    atomic_store_explicit(&r->read_pos, rd + n, memory_order_release);
    return n;
}
uint32_t pcm_ring_trim(pcm_ring *r, uint32_t keep) {
    uint32_t size = pcm_ring_size(r);
    keep -= keep % r->frame_bytes;
    if (size <= keep) return 0;
    uint32_t drop = size - keep;
    atomic_fetch_add_explicit(&r->read_pos, drop, memory_order_release);
    return drop;
}
void pcm_ring_destroy(pcm_ring *r) {
    free(r->data);
    r->data = NULL;
}
