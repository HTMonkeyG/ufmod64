/* play_linux.c - uFMOD x64 Linux functional test
 *
 * Build with -DUSE_ALSA (default), -DUSE_OAL, or -DUSE_OSS.
 * ALSA is opened on the "null" PCM device by this test; OpenAL uses the
 * OpenAL Soft null backend (ALSOFT_DRIVERS=null).  OSS needs /dev/dsp.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef USE_OAL
#include <AL/al.h>
#include <AL/alc.h>
#endif

#define XM_FILE   2
#define XM_NOLOOP 8

#ifdef USE_ALSA
int  uFMOD_ALSAPlaySong(void *lpXM, void *param, int fdwSong, const char *dev);
#define PLAY(xm) uFMOD_ALSAPlaySong((void *)(xm), 0, XM_FILE, "null")
#define STOP()   uFMOD_ALSAPlaySong(0, 0, 0, 0)
#elif defined(USE_OAL)
int  uFMOD_OALPlaySong(void *lpXM, void *param, int fdwSong, unsigned source);
#define PLAY(xm) uFMOD_OALPlaySong((void *)(xm), 0, XM_FILE, src)
#define STOP()   uFMOD_OALPlaySong(0, 0, 0, 0)
#else
int  uFMOD_PlaySong(void *lpXM, void *param, int fdwSong);
#define PLAY(xm) uFMOD_PlaySong((void *)(xm), 0, XM_FILE)
#define STOP()   uFMOD_PlaySong(0, 0, 0)
#endif

void     uFMOD_Jump2Pattern(unsigned pat);
void     uFMOD_Pause(void);
void     uFMOD_Resume(void);
unsigned uFMOD_GetTime(void);
unsigned uFMOD_GetStats(void);
unsigned uFMOD_GetRowOrder(void);
char    *uFMOD_GetTitle(void);
void     uFMOD_SetVolume(unsigned vol);

static void report(void)
{
    printf("title    : %s\n", uFMOD_GetTitle());
    printf("time     : %u ms\n", uFMOD_GetTime());
    printf("row/order: %04x\n", uFMOD_GetRowOrder());
    printf("stats    : %04x\n", uFMOD_GetStats());
}

int main(int argc, char **argv)
{
    const char *xm = argc > 1 ? argv[1] : "mini.xm";
    int seconds = argc > 2 ? atoi(argv[2]) : 2;

    setvbuf(stdout, NULL, _IONBF, 0);

#ifdef USE_OAL
    ALCdevice *dev = alcOpenDevice(NULL);
    if (!dev) { printf("alcOpenDevice failed\n"); return 1; }
    ALCcontext *ctx = alcCreateContext(dev, NULL);
    if (!ctx) { printf("alcCreateContext failed\n"); return 1; }
    alcMakeContextCurrent(ctx);
    ALuint src = 0;
    alGenSources(1, &src);
    if (!src) { printf("alGenSources failed\n"); return 1; }
    printf("driver   : OpenAL (source %u)\n", (unsigned)src);
#elif defined(USE_ALSA)
    printf("driver   : ALSA (null)\n");
#else
    printf("driver   : OSS (/dev/dsp)\n");
#endif

    int r = PLAY(xm);
    printf("PlaySong : %d\n", r);
    if (!r) {
#ifdef USE_OAL
        alDeleteSources(1, &src);
        alcMakeContextCurrent(NULL);
        alcDestroyContext(ctx);
        alcCloseDevice(dev);
#endif
        return 2;
    }

    sleep(1);
#ifdef USE_OAL
    {
        ALint st = 0, pr = 0;
        alGetSourcei(src, AL_SOURCE_STATE, &st);
        alGetSourcei(src, AL_BUFFERS_PROCESSED, &pr);
        printf("src      : state=%04x processed=%d err=%04x\n",
               (unsigned)st, (int)pr, (unsigned)alGetError());
    }
#endif
    report();

    uFMOD_Pause();
    unsigned t1 = uFMOD_GetTime();
    usleep(400000);
    unsigned t2 = uFMOD_GetTime();
    printf("paused   : %u -> %u\n", t1, t2);
    uFMOD_Resume();
    uFMOD_SetVolume(20);

    sleep(seconds);
    report();
    printf("-- stop --\n");
    STOP();

    /* replay to exercise FreeSong + reload + a new mixer thread */
    r = PLAY(xm);
    printf("replay   : %d\n", r);
    if (!r) return 3;
    sleep(1);
    report();
    STOP();

#ifdef USE_OAL
    alDeleteSources(1, &src);
    alcMakeContextCurrent(NULL);
    alcDestroyContext(ctx);
    alcCloseDevice(dev);
#endif
    printf("OK\n");
    return 0;
}
