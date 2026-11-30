#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef int (*callback_t)(unsigned char *, unsigned short);
static _Atomic(callback_t) callback;
static _Atomic int running;
static pthread_t thread;
static int thread_created;
static int mode(const char *name) {
    const char *m = getenv("MOCK_MODE"); return m && !strcmp(m, name);
}
int HAL_AUDIO_PCM_GetInfo(int index, uint32_t *fmt) {
    (void)index; fmt[0]=48000; fmt[1]=2; fmt[2]=mode("bad-format")?32:16; fmt[3]=1;
    return 0;
}
int DILE_AUDIO_PCM_SetVolume(unsigned gain) {
    fprintf(stderr,"mock: gain %u\n",gain); return mode("fail-gain")?-1:0;
}
static void *produce(void *arg) {
    (void)arg;
    int16_t pcm[2048]; for(unsigned i=0;i<2048;i++) pcm[i]=(int16_t)(i%257-128);
    while(atomic_load(&running)) {
        callback_t cb=atomic_load(&callback);
        if(cb && !mode("no-data")) cb((unsigned char*)pcm, mode("malformed")?4095:4096);
        struct timespec delay={0, mode("overflow")?100000:21333333}; nanosleep(&delay,0);
    }
    return 0;
}
int DILE_AUDIO_PCM_StartUpload(int index) {
    (void)index; fputs("mock: start\n",stderr);
    if(mode("fail-start")) return -1;
    atomic_store(&running,1);
    if(pthread_create(&thread,0,produce,0)) return -1;
    thread_created=1; return 0;
}
int DILE_AUDIO_PCM_RegSendPCMCallback(int index, callback_t cb) {
    (void)index; fprintf(stderr,"mock: %s\n",cb?"register":"unregister");
    if(cb && mode("fail-reg")) return -1;
    atomic_store(&callback,cb); return 0;
}
int DILE_AUDIO_PCM_StopUpload(int index) {
    (void)index; fputs("mock: stop\n",stderr);
    atomic_store(&running,0); if(thread_created) pthread_join(thread,0);
    return mode("fail-stop")?-1:0;
}
