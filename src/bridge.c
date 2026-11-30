#define _POSIX_C_SOURCE 200809L
#include "pcm_ring.h"
#include "audio_output.h"
#include "tv_volume.h"
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <time.h>
#include <unistd.h>

typedef int (*pcm_callback)(unsigned char *, unsigned short);
typedef struct { uint32_t rate, channels, bits, opaque; } capture_info;
static pcm_ring ring;
static _Atomic int accepting;
static _Atomic uint32_t callback_count, captured_bytes, dropped_bytes, malformed;
static volatile sig_atomic_t stopping;
static int status_tv_level = -1; /* -1: TV sync off or no report yet */
static unsigned status_scale;
static int capture_callback(unsigned char *data, unsigned short n) {
    if (!atomic_load_explicit(&accepting, memory_order_acquire)) return 0;
    atomic_fetch_add_explicit(&callback_count, 1, memory_order_relaxed);
    atomic_fetch_add_explicit(&captured_bytes, n, memory_order_relaxed);
    int rc = pcm_ring_push(&ring, data, n);
    if (rc < 0) atomic_fetch_add_explicit(&malformed, 1, memory_order_relaxed);
    if (rc <= 0) atomic_fetch_add_explicit(&dropped_bytes, n, memory_order_relaxed);
    return 0;
}
static uint64_t now_ms(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static void on_signal(int sig) { stopping = sig; }
/* --exec-clean CMD...: run CMD in a new session with only stdin/out/err.
 * The controller starts its long-lived supervisor this way: when it is run by
 * a luna service (Homebrew Channel's exec), every inherited descriptor
 * includes that service's luna hub sockets. A detached process keeping them
 * open makes the hub believe the service is still alive after it exits, and
 * all later calls to it hang. Shell redirections cannot portably close fds > 9. */
static int exec_clean(char **cmd) {
    long max = sysconf(_SC_OPEN_MAX);
    if (max < 0 || max > 65536) max = 65536;
    for (long fd = 3; fd < max; fd++) close((int)fd);
    setsid();   /* fails only for a process group leader; harmless then */
    execvp(cmd[0], cmd);
    perror(cmd[0]);
    return 127;
}
static void sleep_ms(unsigned ms) {
    struct timespec t = {ms / 1000, (long)(ms % 1000) * 1000000};
    nanosleep(&t, NULL);
}
static unsigned number(const char *s, unsigned min, unsigned max, const char *name) {
    char *end; errno = 0;
    unsigned long n = strtoul(s, &end, 10);
    if (errno || !*s || *end || n < min || n > max) {
        fprintf(stderr, "Invalid %s: %s (range %u..%u)\n", name, s, min, max);
        exit(2);
    }
    return (unsigned)n;
}
static unsigned read_volume(const char *path, unsigned current) {
    if (!path) return current;
    FILE *f = fopen(path, "r");
    if (!f) return current;
    char text[32], *end;
    if (!fgets(text, sizeof(text), f)) { fclose(f); return current; }
    fclose(f);
    errno = 0;
    unsigned long value = strtoul(text, &end, 10);
    if (end == text || errno || value > 100) return current;
    while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') end++;
    if (*end) return current;
    if (current != value) fprintf(stderr, "Software playback volume=%lu%%\n", value);
    return (unsigned)value;
}
static void usage(void) {
    puts("webOS4 Audio Bridge 1.2\n"
         "Usage: lg-pcm-usb [options]\n"
         "  --output alsa|pulse|file  Default: alsa (direct USB)\n"
         "  --device NAME            Default: usb_dac (pulse), hw:1,0 (alsa)\n"
         "  --volume 0..100          Software playback volume (default 1)\n"
         "  --volume-file PATH       Read live volume 0..100 from a text file\n"
         "  --tv-volume              Multiply by the live webOS volume/mute (luna)\n"
         "  --gain 0..127            DILE capture gain (default 127 = unity)\n"
         "  --buffer-ms 40..2000     Maximum software queue target (default 120)\n"
         "  --latency-ms 10..500     Output latency request (default 80)\n"
         "  --timeout 1..60          No-PCM/output-stall timeout seconds (default 5)\n"
         "  --duration 1..86400      Stop after N seconds (default unlimited)\n"
         "  --status PATH           Write runtime JSON every second\n"
         "  --probe                 Report HAL format without starting capture\n"
         "  --help                  Show this help\n"
         "  --exec-clean CMD...     (internal) run CMD detached, closing inherited fds\n"
         "Capture uses index 0. File output requires --device PATH; raw s16le, exclusive create.\n"
         "Use Ctrl+C or SIGTERM to unregister the callback and stop capture.");
}
typedef struct {
    uint64_t captured, callbacks, dropped, submitted, nonzero_samples, samples;
    uint32_t prev_captured, prev_callbacks, prev_dropped;
    unsigned peak;
} metrics;
static void collect(metrics *m) {
    uint32_t c = atomic_load_explicit(&captured_bytes, memory_order_relaxed);
    uint32_t cb = atomic_load_explicit(&callback_count, memory_order_relaxed);
    uint32_t d = atomic_load_explicit(&dropped_bytes, memory_order_relaxed);
    m->captured += (uint32_t)(c - m->prev_captured); m->prev_captured = c;
    m->callbacks += (uint32_t)(cb - m->prev_callbacks); m->prev_callbacks = cb;
    m->dropped += (uint32_t)(d - m->prev_dropped); m->prev_dropped = d;
}
static void report(const char *path, const char *state, const capture_info *fmt,
                   metrics *m, uint64_t elapsed, uint64_t xruns) {
    collect(m);
    /* With --status the JSON carries the periodic counters; keep the
     * long-running log to events and the final summary. */
    if (!path || strcmp(state, "running")) fprintf(stderr, "%s elapsed_ms=%" PRIu64 " callbacks=%" PRIu64
            " captured=%" PRIu64 " submitted=%" PRIu64 " dropped=%" PRIu64
            " queue=%u peak=%u nonzero_samples=%" PRIu64 " xruns=%" PRIu64
            " scale=%u tv_volume=%d\n",
            state, elapsed, m->callbacks, m->captured, m->submitted, m->dropped,
            ring.data ? pcm_ring_size(&ring) : 0, m->peak, m->nonzero_samples, xruns,
            status_scale, status_tv_level);
    if (!path) return;
    char tmp[1024];
    int len = snprintf(tmp, sizeof(tmp), "%s.tmp.%ld", path, (long)getpid());
    if (len < 0 || (size_t)len >= sizeof(tmp)) return;
    int fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) { perror("status temp file"); return; }
    FILE *f = fdopen(fd, "w");
    if (!f) { close(fd); unlink(tmp); return; }
    fprintf(f, "{\"state\":\"%s\",\"pid\":%ld,\"rate\":%u,\"channels\":%u,"
            "\"bits\":%u,\"elapsed_ms\":%" PRIu64 ",\"callbacks\":%" PRIu64
            ",\"captured_bytes\":%" PRIu64 ",\"submitted_bytes\":%" PRIu64
            ",\"dropped_bytes\":%" PRIu64 ",\"queue_bytes\":%u,\"peak\":%u,"
            "\"nonzero_samples\":%" PRIu64 ",\"xruns\":%" PRIu64
            ",\"scale\":%u,\"tv_volume\":%d}\n",
            state, (long)getpid(), fmt->rate, fmt->channels, fmt->bits, elapsed,
            m->callbacks, m->captured, m->submitted, m->dropped,
            ring.data ? pcm_ring_size(&ring) : 0, m->peak, m->nonzero_samples, xruns,
            status_scale, status_tv_level);
    int failed = ferror(f);
    if (fclose(f)) failed = 1;
    if (failed || rename(tmp, path)) { perror("status update"); unlink(tmp); }
}
#define RESOLVE(handle, fn, symbol) do { *(void **)(&(fn)) = dlsym(handle, symbol); \
    if (!(fn)) { fprintf(stderr, "%s: %s\n", symbol, dlerror()); goto cleanup; } } while (0)
int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "--exec-clean")) return exec_clean(argv + 2);
    const char *backend = "alsa", *device = NULL, *status = NULL, *volume_file = NULL;
    unsigned volume = 1, gain = 127, buffer_ms = 120, latency_ms = 80, timeout = 5, duration = 0;
    int probe = 0, tv_sync = 0;
    static const struct option opts[] = {
        {"output",1,0,'o'}, {"device",1,0,'d'}, {"volume",1,0,'v'}, {"gain",1,0,'g'},
        {"buffer-ms",1,0,'b'}, {"latency-ms",1,0,'l'}, {"timeout",1,0,'t'},
        {"duration",1,0,'n'}, {"status",1,0,'s'}, {"volume-file",1,0,'V'}, {"tv-volume",0,0,'T'},
        {"probe",0,0,'p'}, {"help",0,0,'h'}, {0,0,0,0}
    };
    int opt;
    while ((opt = getopt_long(argc, argv, "", opts, NULL)) != -1) {
        switch (opt) {
        case 'o': backend = optarg; break;
        case 'd': device = optarg; break;
        case 'v': volume = number(optarg,0,100,"volume"); break;
        case 'g': gain = number(optarg,0,127,"gain"); break;
        case 'b': buffer_ms = number(optarg,40,2000,"buffer-ms"); break;
        case 'l': latency_ms = number(optarg,10,500,"latency-ms"); break;
        case 't': timeout = number(optarg,1,60,"timeout"); break;
        case 'n': duration = number(optarg,1,86400,"duration"); break;
        case 's': status = optarg; break;
        case 'V': volume_file = optarg; break;
        case 'p': probe = 1; break;
        case 'T': tv_sync = 1; break;
        case 'h': usage(); return 0;
        default: return 2;
        }
    }
    if (optind != argc || (strcmp(backend,"pulse") && strcmp(backend,"alsa") && strcmp(backend,"file"))) {
        usage(); return 2;
    }
    if (!device) {
        if (!strcmp(backend,"file")) { fputs("File output needs --device PATH\n",stderr); return 2; }
        device = !strcmp(backend,"alsa") ? "hw:1,0" : "usb_dac";
    }
    struct sigaction sa; memset(&sa, 0, sizeof(sa)); sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask); sigaction(SIGINT, &sa, NULL); sigaction(SIGTERM, &sa, NULL);
    int lock = open("/tmp/lg-pcm-usb.capture.lock", O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB)) {
        fputs("Capture lock unavailable: another bridge is running or lock cannot be opened\n", stderr);
        if (lock >= 0) close(lock);
        return 3;
    }
    int result = 1, start_attempted = 0, registered = 0;
    int (*start)(int) = NULL, (*stop)(int) = NULL;
    int (*reg)(int, pcm_callback) = NULL;
    int (*set_volume)(unsigned) = NULL;
    int (*get_info)(int, capture_info *) = NULL;
    audio_output *out = NULL;
    tv_volume *tv = NULL;
    metrics m = {0}; capture_info fmt = {0};
    uint64_t begin = now_ms();
    void *hal = dlopen("libhal_audio_pcm.so.2", RTLD_NOW | RTLD_GLOBAL);
    if (!hal) { fprintf(stderr, "HAL: %s\n", dlerror()); goto cleanup; }
    void *dile = dlopen("libdile_audio_pcm.so.1", RTLD_NOW | RTLD_GLOBAL);
    if (!dile) { fprintf(stderr, "DILE: %s\n", dlerror()); goto cleanup; }
    RESOLVE(hal, get_info, "HAL_AUDIO_PCM_GetInfo");
    RESOLVE(dile, start, "DILE_AUDIO_PCM_StartUpload");
    RESOLVE(dile, stop, "DILE_AUDIO_PCM_StopUpload");
    RESOLVE(dile, reg, "DILE_AUDIO_PCM_RegSendPCMCallback");
    RESOLVE(dile, set_volume, "DILE_AUDIO_PCM_SetVolume");
    int rc = get_info(0, &fmt);
    if (rc) { fprintf(stderr, "HAL GetInfo failed: %d\n", rc); goto cleanup; }
    fprintf(stderr, "HAL capture[0]: %u Hz, %u channels, %u bits, opaque=%u\n",
            fmt.rate, fmt.channels, fmt.bits, fmt.opaque);
    if (fmt.bits != 16 || (fmt.channels != 1 && fmt.channels != 2) ||
        fmt.rate < 8000 || fmt.rate > 192000) {
        fputs("Unsupported HAL format; refusing to reinterpret PCM\n", stderr); goto cleanup;
    }
    if (probe) { result = 0; goto cleanup; }
    unsigned bytes_per_second = fmt.rate * fmt.channels * 2;
    unsigned queue_limit = bytes_per_second * buffer_ms / 1000;
    queue_limit -= queue_limit % (fmt.channels * 2);
    uint32_t cap = 65536; /* A HAL callback has at most 65535 bytes. */
    while (cap < queue_limit * 2) cap *= 2;
    if (pcm_ring_init(&ring, cap, fmt.channels * 2)) { fputs("Ring allocation failed\n",stderr); goto cleanup; }
    out = audio_output_open(backend, device, fmt.rate, fmt.channels, latency_ms);
    if (!out) goto cleanup;
    volume = read_volume(volume_file, volume);
    fprintf(stderr, "Output %s:%s, software volume=%u%%%s, gain=%u, queue target=%ums\n",
            backend, device, volume, tv_sync ? " x TV volume" : "", gain, buffer_ms);
    if (tv_sync && !(tv = tv_volume_open())) { fputs("TV volume subscription failed\n", stderr); goto cleanup; }
    if (stopping) { result = 0; goto cleanup; }
    rc = set_volume(gain);
    if (rc) { fprintf(stderr, "DILE SetVolume failed: %d\n", rc); goto cleanup; }
    start_attempted = 1;
    rc = start(0);
    if (rc) { fprintf(stderr, "DILE StartUpload failed: %d\n", rc); goto cleanup; }
    atomic_store_explicit(&accepting, 1, memory_order_release);
    rc = reg(0, capture_callback);
    if (rc) { fprintf(stderr, "DILE callback registration failed: %d\n", rc); goto cleanup; }
    registered = 1;
    begin = now_ms();
    uint64_t last_capture = begin, last_output = begin, next_report = begin + 1000, next_volume = begin + 250;
    uint64_t previous_captured = 0;
    /* Q16 linear amplitude; UINT32_MAX = no previous block (start at target).
     * With --tv-volume output is silent until the first webOS volume report. */
    uint32_t gain_q16 = UINT32_MAX;
    unsigned char pending[4096]; size_t pending_size = 0, pending_pos = 0;
    result = 0;
    while (!stopping) {
        uint64_t now = now_ms();
        if (now >= next_volume) {
            volume = read_volume(volume_file, volume); next_volume = now + 250;
        }
        int tv_level = tv ? tv_volume_poll(tv) : 100;
        status_scale = volume; status_tv_level = tv ? tv_level : -1;
        if (duration && now - begin >= (uint64_t)duration * 1000) break;
        collect(&m);
        if (m.captured != previous_captured) { last_capture = now; previous_captured = m.captured; }
        if (atomic_load_explicit(&malformed, memory_order_relaxed)) {
            fputs("HAL returned invalid/non-frame-aligned PCM\n", stderr); result = 4; break;
        }
        if (now - last_capture > timeout * 1000u) {
            fputs("No PCM callbacks: capture timed out\n", stderr); result = 4; break;
        }
        if (audio_output_pump(out)) { result = 5; break; }
        if (pcm_ring_size(&ring) > queue_limit) {
            m.dropped += pcm_ring_trim(&ring, queue_limit / 2);
        }
        if (pending_pos == pending_size) {
            pending_size = pcm_ring_pop(&ring, pending, sizeof(pending)); pending_pos = 0;
            uint32_t target = (uint32_t)(((uint64_t)volume * (unsigned)(tv_level < 0 ? 0 : tv_level)
                                          << 16) / 10000);
            size_t frame = fmt.channels * 2, frames = pending_size / frame;
            if (gain_q16 == UINT32_MAX) gain_q16 = target;
            for (size_t i = 0; i + 1 < pending_size; i += 2) {
                int16_t sample; memcpy(&sample, pending + i, 2);
                unsigned peak = sample < 0 ? (unsigned)(-(int)sample) : (unsigned)sample;
                if (peak > m.peak) m.peak = peak;
                m.nonzero_samples += sample != 0; m.samples++;
                /* Linear ramp across this block avoids zipper clicks on key repeat. */
                int64_t g = gain_q16 + ((int64_t)target - gain_q16) * (int64_t)(i / frame + 1) / (int64_t)frames;
                sample = (int16_t)(((int64_t)sample * g) / 65536);
                memcpy(pending + i, &sample, 2);
            }
            if (frames) gain_q16 = target;
        }
        if (pending_size > pending_pos) {
            long written = audio_output_write(out, pending + pending_pos, pending_size - pending_pos);
            if (written < 0) { result = 5; break; }
            if (written) {
                pending_pos += (size_t)written; m.submitted += (uint64_t)written; last_output = now;
            } else if (now - last_output > timeout * 1000u) {
                fputs("Playback stalled\n", stderr); result = 5; break;
            }
        } else last_output = now;
        if (now >= next_report) {
            report(status, "running", &fmt, &m, now - begin, audio_output_xruns(out));
            next_report = now + 1000;
        }
        sleep_ms(2);
    }
cleanup:
    atomic_store_explicit(&accepting, 0, memory_order_release);
    if (registered) {
        int err = reg(0, NULL);
        if (err) { fprintf(stderr, "DILE callback removal failed: %d\n", err); result = 6; }
    }
    if (start_attempted) {
        int err = stop(0);
        if (err) { fprintf(stderr, "DILE StopUpload failed: %d\n", err); result = 6; }
        else fputs("DILE callback removed; capture stopped\n", stderr);
    }
    report(status, result ? "error" : "stopped", &fmt, &m, now_ms() - begin,
           out ? audio_output_xruns(out) : 0);
    audio_output_close(out);
    tv_volume_close(tv);
    /* HAL owns a callback thread with no documented join API. Keep the callback
     * code, ring storage and dlopen references alive until process teardown,
     * even after unregister/stop, to make a late callback harmless. */
    close(lock);
    return result;
}
