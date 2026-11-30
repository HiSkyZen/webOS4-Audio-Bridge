#ifndef PCM_RING_H
#define PCM_RING_H
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

/* Single HAL producer / single playback consumer. Positions wrap modulo 2^32.
 * Producer never advances the reader, including when full. All sizes are frames.
 */
typedef struct {
    unsigned char *data;
    uint32_t capacity, frame_bytes;
    _Atomic uint32_t read_pos, write_pos;
} pcm_ring;
int pcm_ring_init(pcm_ring *r, uint32_t capacity, uint32_t frame_bytes);
uint32_t pcm_ring_size(const pcm_ring *r);
int pcm_ring_push(pcm_ring *r, const void *data, uint32_t bytes);
uint32_t pcm_ring_pop(pcm_ring *r, void *data, uint32_t bytes);
uint32_t pcm_ring_trim(pcm_ring *r, uint32_t keep_bytes);
void pcm_ring_destroy(pcm_ring *r);
#endif
