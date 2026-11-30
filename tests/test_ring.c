#include "pcm_ring.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <sched.h>

static pcm_ring concurrent;
static void *producer(void *arg) {
    (void)arg;
    for (uint32_t i = 1; i <= 1000000; i++) {
        while (!pcm_ring_push(&concurrent, &i, sizeof(i))) sched_yield();
    }
    return NULL;
}
int main(void) {
    pcm_ring r;
    assert(pcm_ring_init(&r, 60, 4) < 0);
    assert(pcm_ring_init(&r, 64, 0) < 0);
    assert(!pcm_ring_init(&r, 64, 4));
    unsigned char in[64], out[64];
    for (unsigned i = 0; i < sizeof(in); i++) in[i] = (unsigned char)i;
    assert(pcm_ring_push(&r, in, 3) == -1);
    assert(pcm_ring_push(&r, in, 64) == 1);
    assert(pcm_ring_push(&r, in, 4) == 0);
    assert(pcm_ring_pop(&r, out, 40) == 40 && !memcmp(in, out, 40));
    assert(pcm_ring_push(&r, in, 40) == 1);
    assert(pcm_ring_pop(&r, out, 64) == 64);
    assert(!memcmp(out, in + 40, 24) && !memcmp(out + 24, in, 40));
    assert(pcm_ring_size(&r) == 0);
    atomic_store(&r.read_pos, UINT32_MAX - 15);
    atomic_store(&r.write_pos, UINT32_MAX - 15);
    assert(pcm_ring_push(&r, in, 32) == 1);
    assert(pcm_ring_pop(&r, out, 32) == 32 && !memcmp(in, out, 32));
    assert(pcm_ring_push(&r, in, 64) == 1);
    assert(pcm_ring_trim(&r, 18) == 48);
    assert(pcm_ring_pop(&r, out, 64) == 16 && !memcmp(out, in + 48, 16));
    pcm_ring_destroy(&r);
    assert(!pcm_ring_init(&concurrent, 4096, 4));
    pthread_t thread; assert(!pthread_create(&thread, NULL, producer, NULL));
    for (uint32_t i = 1; i <= 1000000; i++) {
        uint32_t got;
        while (!pcm_ring_pop(&concurrent, &got, 4)) sched_yield();
        assert(got == i);
    }
    assert(!pthread_join(thread, NULL));
    assert(!pcm_ring_size(&concurrent));
    pcm_ring_destroy(&concurrent);
    puts("PASS: frame alignment, full/empty, wraparound, overflow, trim, 1M concurrent frames");
    return 0;
}
