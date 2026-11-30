#define _POSIX_C_SOURCE 200809L
#include "audio_output.h"
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* Stable public C ABI subset, resolved at runtime so no LG SDK or development
 * headers are needed on the TV. Numeric enums follow the public alsa-lib 1.1
 * (pcm.h) and PulseAudio 10 (def.h, stream.h) headers.
 * Only signed little-endian 16-bit interleaved PCM is supported by this build.
 */
typedef struct { int format; uint32_t rate; uint8_t channels; } sample_spec;
typedef struct { uint32_t maxlength, tlength, prebuf, minreq, fragsize; } buffer_attr;
struct audio_output {
    int kind, fd;
    unsigned frame_bytes;
    uint64_t xruns;
    char *device_name;
    void *lib, *loop, *ctx, *stream, *pcm;
    void *(*pa_mainloop_new)(void);
    void *(*pa_mainloop_get_api)(void *);
    int (*pa_mainloop_iterate)(void *, int, int *);
    void (*pa_mainloop_free)(void *);
    void *(*pa_context_new)(void *, const char *);
    int (*pa_context_connect)(void *, const char *, int, const void *);
    int (*pa_context_get_state)(const void *);
    int (*pa_context_errno)(const void *);
    const char *(*pa_strerror)(int);
    void (*pa_context_disconnect)(void *);
    void (*pa_context_unref)(void *);
    void *(*pa_context_move_sink_input_by_name)(void *, uint32_t, const char *, void (*)(void *, int, void *), void *);
    int (*pa_operation_get_state)(const void *);
    void (*pa_operation_cancel)(void *);
    void (*pa_operation_unref)(void *);
    void *(*pa_stream_new)(void *, const char *, const sample_spec *, const void *);
    int (*pa_stream_connect_playback)(void *, const char *, const buffer_attr *, int, const void *, void *);
    int (*pa_stream_get_state)(const void *);
    uint32_t (*pa_stream_get_index)(const void *);
    const char *(*pa_stream_get_device_name)(const void *);
    size_t (*pa_stream_writable_size)(const void *);
    int (*pa_stream_write)(void *, const void *, size_t, void (*)(void *), int64_t, int);
    void (*pa_stream_set_underflow_callback)(void *, void (*)(void *, void *), void *);
    int (*pa_stream_disconnect)(void *);
    void (*pa_stream_unref)(void *);
    int (*pa_parse_sample_format)(const char *);
    int (*snd_pcm_open)(void **, const char *, int, int);
    int (*snd_pcm_set_params)(void *, int, int, unsigned, unsigned, int, unsigned);
    long (*snd_pcm_writei)(void *, const void *, unsigned long);
    int (*snd_pcm_prepare)(void *);
    int (*snd_pcm_resume)(void *);
    int (*snd_pcm_drop)(void *);
    int (*snd_pcm_close)(void *);
    int (*snd_pcm_format_value)(const char *);
    const char *(*snd_strerror)(int);
};
#define LOAD(name) do { *(void **)(&o->name) = dlsym(o->lib, #name); \
    if (!o->name) { fprintf(stderr, "Missing %s: %s\n", #name, dlerror()); goto fail; } } while (0)
static uint64_t now_ms(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static void underflow(void *stream, void *userdata) {
    (void)stream; ((audio_output *)userdata)->xruns++;
}
static int pulse_wait(audio_output *o, int stream) {
    uint64_t until = now_ms() + 5000;
    do {
        if (o->pa_mainloop_iterate(o->loop, 0, NULL) < 0) return -1;
        int state = stream ? o->pa_stream_get_state(o->stream) : o->pa_context_get_state(o->ctx);
        if (state == (stream ? 2 : 4)) return 0;
        if (state >= (stream ? 3 : 5)) break;
        struct timespec t = {0, 2000000}; nanosleep(&t, NULL);
    } while (now_ms() < until);
    fprintf(stderr, "PulseAudio connection failed/timed out: %s\n",
            o->pa_strerror(o->pa_context_errno(o->ctx)));
    return -1;
}
audio_output *audio_output_open(const char *backend, const char *device,
                               unsigned rate, unsigned channels, unsigned latency_ms) {
    audio_output *o = calloc(1, sizeof(*o));
    if (!o) return NULL;
    o->fd = -1; o->frame_bytes = channels * 2;
    if (!strcmp(backend, "file")) {
        o->kind = 2;
        o->fd = open(device, O_WRONLY | O_CREAT | O_EXCL | O_NONBLOCK | O_CLOEXEC, 0600);
        if (o->fd < 0) { perror(device); goto fail; }
        return o;
    }
    if (!strcmp(backend, "alsa")) {
        o->kind = 1;
        o->lib = dlopen("libasound.so.2", RTLD_NOW | RTLD_LOCAL);
        if (!o->lib) { fprintf(stderr, "%s\n", dlerror()); goto fail; }
        LOAD(snd_pcm_open); LOAD(snd_pcm_set_params); LOAD(snd_pcm_writei);
        LOAD(snd_pcm_prepare); LOAD(snd_pcm_resume); LOAD(snd_pcm_drop);
        LOAD(snd_pcm_close); LOAD(snd_pcm_format_value); LOAD(snd_strerror);
        /* PLAYBACK=0, NONBLOCK=1, RW_INTERLEAVED=3. First the exact capture
         * format on the raw device (no conversion). USB Audio Class devices
         * that lack S16_LE / this rate / stereo (24/32-bit-only DACs, 44.1kHz-only
         * or multichannel devices) are retried through ALSA's plug layer
         * ("plughw:"), which converts format, rate and channel count. */
        int rc = o->snd_pcm_open(&o->pcm, device, 0, 1);
        if (rc >= 0) rc = o->snd_pcm_set_params(o->pcm, o->snd_pcm_format_value("S16_LE"),
                                              3, channels, rate, 0, latency_ms * 1000);
        if (rc < 0 && rc != -ENODEV && !strncmp(device, "hw:", 3)) {
            char plug[128];
            fprintf(stderr, "ALSA %s: %s; retrying with format/rate conversion\n", device, o->snd_strerror(rc));
            if (o->pcm) { o->snd_pcm_close(o->pcm); o->pcm = NULL; }
            snprintf(plug, sizeof(plug), "plug%s", device);
            rc = o->snd_pcm_open(&o->pcm, plug, 0, 1);
            if (rc >= 0) rc = o->snd_pcm_set_params(o->pcm, o->snd_pcm_format_value("S16_LE"),
                                                  3, channels, rate, 1, latency_ms * 1000);
            if (rc >= 0) fprintf(stderr, "ALSA output via %s (converted)\n", plug);
            else device = plug;
        }
        if (rc < 0) { fprintf(stderr, "ALSA %s: %s\n", device, o->snd_strerror(rc)); goto fail; }
        return o;
    }
    o->lib = dlopen("libpulse.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!o->lib) { fprintf(stderr, "%s\n", dlerror()); goto fail; }
    LOAD(pa_mainloop_new); LOAD(pa_mainloop_get_api); LOAD(pa_mainloop_iterate); LOAD(pa_mainloop_free);
    LOAD(pa_context_new); LOAD(pa_context_connect); LOAD(pa_context_get_state); LOAD(pa_context_errno);
    LOAD(pa_strerror); LOAD(pa_context_disconnect); LOAD(pa_context_unref); LOAD(pa_stream_new);
    LOAD(pa_stream_connect_playback); LOAD(pa_stream_get_state); LOAD(pa_stream_writable_size);
    LOAD(pa_stream_write); LOAD(pa_stream_disconnect); LOAD(pa_stream_unref); LOAD(pa_parse_sample_format);
    LOAD(pa_stream_set_underflow_callback);
    LOAD(pa_context_move_sink_input_by_name); LOAD(pa_operation_get_state);
    LOAD(pa_operation_cancel); LOAD(pa_operation_unref); LOAD(pa_stream_get_index);
    LOAD(pa_stream_get_device_name);
    o->loop = o->pa_mainloop_new();
    if (!o->loop) goto fail;
    o->ctx = o->pa_context_new(o->pa_mainloop_get_api(o->loop), "webOS4 Audio Bridge");
    if (!o->ctx || o->pa_context_connect(o->ctx, NULL, 1, NULL) < 0 || pulse_wait(o, 0)) goto fail;
    sample_spec spec = {o->pa_parse_sample_format("s16le"), rate, (uint8_t)channels};
    o->stream = o->pa_stream_new(o->ctx, "TV PCM to USB Audio", &spec, NULL);
    if (!o->stream) goto fail;
    uint32_t target = rate * o->frame_bytes * latency_ms / 1000;
    target -= target % o->frame_bytes;
    buffer_attr attr = {target * 2, target, target, UINT32_MAX, UINT32_MAX};
    /* LG module-palm-policy overrides the requested sink during creation.
     * Explicitly move only our stream after READY, then validate the real sink.
     * DONT_MOVE would also forbid this explicit correction on this firmware. */
    if (o->pa_stream_connect_playback(o->stream, device, &attr, 0x2000, NULL, NULL) < 0 ||
        pulse_wait(o, 1)) goto fail;
    const char *actual = o->pa_stream_get_device_name(o->stream);
    if (!actual || strcmp(actual, device)) {
        fprintf(stderr, "PulseAudio policy selected %s; moving bridge to %s\n", actual ? actual : "(none)", device);
        void *op = o->pa_context_move_sink_input_by_name(o->ctx, o->pa_stream_get_index(o->stream), device, NULL, NULL);
        if (!op) goto fail;
        uint64_t until = now_ms() + 5000;
        while (o->pa_operation_get_state(op) == 0 && now_ms() < until) {
            if (o->pa_mainloop_iterate(o->loop, 0, NULL) < 0) break;
            struct timespec t = {0, 2000000}; nanosleep(&t, NULL);
        }
        if (o->pa_operation_get_state(op) == 0) o->pa_operation_cancel(op);
        o->pa_operation_unref(op);
        actual = o->pa_stream_get_device_name(o->stream);
        if (!actual || strcmp(actual, device)) {
            fprintf(stderr, "PulseAudio could not route to %s: %s\n", device,
                    o->pa_strerror(o->pa_context_errno(o->ctx))); goto fail;
        }
    }
    o->device_name = strdup(device);
    if (!o->device_name) goto fail;
    fprintf(stderr, "Verified PulseAudio sink: %s\n", actual);
    o->pa_stream_set_underflow_callback(o->stream, underflow, o);
    return o;
fail:
    audio_output_close(o);
    return NULL;
}
int audio_output_pump(audio_output *o) {
    if (o->kind) return 0;
    if (o->pa_mainloop_iterate(o->loop, 0, NULL) < 0 ||
        o->pa_context_get_state(o->ctx) != 4 || o->pa_stream_get_state(o->stream) != 2) {
        fprintf(stderr, "PulseAudio disconnected: %s\n", o->pa_strerror(o->pa_context_errno(o->ctx)));
        return -1;
    }
    const char *actual = o->pa_stream_get_device_name(o->stream);
    if (!actual || strcmp(actual, o->device_name)) {
        fprintf(stderr, "PulseAudio moved away from USB sink (%s); stopping\n", actual ? actual : "none");
        return -1;
    }
    return 0;
}
long audio_output_write(audio_output *o, const void *data, size_t n) {
    if (o->kind == 2) {
        ssize_t rc = write(o->fd, data, n);
        if (rc < 0 && (errno == EAGAIN || errno == EINTR)) return 0;
        if (rc < 0) perror("PCM file write");
        return (long)rc;
    }
    if (o->kind == 1) {
        long rc = o->snd_pcm_writei(o->pcm, data, n / o->frame_bytes);
        if (rc >= 0) return rc * o->frame_bytes;
        if (rc == -EAGAIN || rc == -EINTR) return 0;
        if (rc == -EPIPE || rc == -ESTRPIPE) {
            o->xruns++;
            int recover = rc == -ESTRPIPE ? o->snd_pcm_resume(o->pcm) : o->snd_pcm_prepare(o->pcm);
            if (recover == -EAGAIN) return 0;
            if (recover >= 0 || o->snd_pcm_prepare(o->pcm) >= 0) return 0;
        }
        fprintf(stderr, "ALSA write: %s\n", o->snd_strerror((int)rc));
        return -1;
    }
    size_t writable = o->pa_stream_writable_size(o->stream);
    if (writable == (size_t)-1) return -1;
    if (n > writable) n = writable;
    n -= n % o->frame_bytes;
    if (!n) return 0;
    if (o->pa_stream_write(o->stream, data, n, NULL, 0, 0) < 0) return -1;
    return (long)n;
}
uint64_t audio_output_xruns(const audio_output *o) { return o->xruns; }
void audio_output_close(audio_output *o) {
    if (!o) return;
    if (o->fd >= 0) close(o->fd);
    if (o->pcm && o->snd_pcm_close) {
        if (o->snd_pcm_drop) o->snd_pcm_drop(o->pcm);
        o->snd_pcm_close(o->pcm);
    }
    if (o->stream && o->pa_stream_unref) {
        if (o->pa_stream_disconnect) o->pa_stream_disconnect(o->stream);
        o->pa_stream_unref(o->stream);
    }
    if (o->ctx && o->pa_context_unref) {
        if (o->pa_context_disconnect) o->pa_context_disconnect(o->ctx);
        o->pa_context_unref(o->ctx);
    }
    if (o->loop && o->pa_mainloop_free) o->pa_mainloop_free(o->loop);
    if (o->lib) dlclose(o->lib);
    free(o->device_name);
    free(o);
}
