#define _GNU_SOURCE
#include "tv_volume.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

struct tv_volume {
    pid_t pid;
    int fd, volume, muted, level;
    unsigned failures;
    uint64_t restart_at;
    size_t len;
    char buf[2048];
};
static uint64_t now_ms(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static void spawn(tv_volume *t) {
    int p[2];
    if (pipe2(p, O_CLOEXEC)) { perror("TV volume pipe"); return; }
    pid_t pid = fork();
    if (pid < 0) { perror("TV volume fork"); close(p[0]); close(p[1]); return; }
    if (!pid) {
        /* Only async-signal-safe calls: the HAL callback thread exists here. */
        prctl(PR_SET_PDEATHSIG, SIGTERM);
        int null = open("/dev/null", O_RDWR);
        if (null >= 0) { dup2(null, 0); dup2(null, 2); }
        dup2(p[1], 1);
        const char *cmd = getenv("LG_TV_VOLUME_CMD");
        if (cmd) execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        else execlp("luna-send", "luna-send", "-i", "luna://com.webos.audio/getVolume",
                    "{\"subscribe\":true}", (char *)NULL);
        _exit(127);
    }
    close(p[1]);
    fcntl(p[0], F_SETFL, fcntl(p[0], F_GETFL) | O_NONBLOCK);
    t->pid = pid; t->fd = p[0]; t->len = 0;
}
static void reap(tv_volume *t, int sig) {
    if (t->fd >= 0) { close(t->fd); t->fd = -1; }
    if (t->pid <= 0) return;
    if (sig) kill(t->pid, sig);
    for (int i = 0; i < 50; i++) {
        if (waitpid(t->pid, NULL, WNOHANG) != 0) { t->pid = -1; return; }
        struct timespec d = {0, 10000000}; nanosleep(&d, NULL);
    }
    kill(t->pid, SIGKILL); waitpid(t->pid, NULL, 0); t->pid = -1;
}
/* Each reply is one compact JSON object per line. Only two scalar keys are
 * needed; "volumeMax" does not match the quoted "volume": key. */
static void parse(tv_volume *t, char *line) {
    char *v = strstr(line, "\"volume\":"), *m = strstr(line, "\"muted\":");
    if (!v && !m) return;
    if (v) {
        char *end; long n = strtol(v + 9, &end, 10);
        /* Fixed-level outputs (line out, optical) report -1. */
        if (end != v + 9) t->volume = n < 0 ? 100 : n > 100 ? 100 : (int)n;
    }
    if (m) t->muted = !strncmp(m + 8, "true", 4);
    if (t->volume < 0) return;
    int level = t->muted ? 0 : t->volume;
    if (level != t->level)
        fprintf(stderr, "TV volume=%d muted=%d -> TV level %d%%\n", t->volume, t->muted, level);
    t->level = level; t->failures = 0;
}
tv_volume *tv_volume_open(void) {
    tv_volume *t = calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->pid = -1; t->fd = -1; t->volume = -1; t->level = -1;
    spawn(t);
    if (t->fd < 0) { free(t); return NULL; }
    return t;
}
int tv_volume_poll(tv_volume *t) {
    if (t->fd < 0) {
        if (now_ms() >= t->restart_at) spawn(t);
        return t->level;
    }
    for (;;) {
        ssize_t n = read(t->fd, t->buf + t->len, sizeof(t->buf) - 1 - t->len);
        if (n < 0 && (errno == EAGAIN || errno == EINTR)) break;
        if (n <= 0) {
            reap(t, 0);
            unsigned delay = t->failures < 5 ? 1000u << t->failures : 30000u;
            t->failures++;
            fprintf(stderr, "TV volume subscription ended; retry in %ums (keeping %d%%)\n",
                    delay, t->level);
            t->restart_at = now_ms() + delay;
            break;
        }
        t->len += (size_t)n; t->buf[t->len] = 0;
        char *start = t->buf, *nl;
        while ((nl = strchr(start, '\n'))) { *nl = 0; parse(t, start); start = nl + 1; }
        t->len -= (size_t)(start - t->buf);
        memmove(t->buf, start, t->len);
        if (t->len == sizeof(t->buf) - 1) t->len = 0; /* oversized line: drop */
    }
    return t->level;
}
void tv_volume_close(tv_volume *t) {
    if (!t) return;
    reap(t, SIGTERM);
    free(t);
}
