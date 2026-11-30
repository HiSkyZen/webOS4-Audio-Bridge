#ifndef TV_VOLUME_H
#define TV_VOLUME_H
/* Follows the active webOS volume scenario (TV speaker, headphone, ...) through
 * a `luna-send -i luna://com.webos.audio/getVolume {"subscribe":true}` child.
 * LG_TV_VOLUME_CMD replaces the child with `/bin/sh -c CMD` for tests.
 */
typedef struct tv_volume tv_volume;
tv_volume *tv_volume_open(void);
/* Nonblocking. Returns 0..100 (0 while muted), or -1 until the first report. */
int tv_volume_poll(tv_volume *t);
void tv_volume_close(tv_volume *t);
#endif
