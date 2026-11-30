#ifndef AUDIO_OUTPUT_H
#define AUDIO_OUTPUT_H
#include <stddef.h>
#include <stdint.h>
typedef struct audio_output audio_output;
audio_output *audio_output_open(const char *backend, const char *device,
                               unsigned rate, unsigned channels, unsigned latency_ms);
/* Nonblocking: bytes accepted, 0 for backpressure, -1 for a terminal error. */
long audio_output_write(audio_output *out, const void *data, size_t bytes);
int audio_output_pump(audio_output *out);
void audio_output_close(audio_output *out);
uint64_t audio_output_xruns(const audio_output *out);
#endif
