/* ufmodplay.c - general uFMOD x64 player
 *
 * Build modes:
 *   (default)              dynamic: loads ufmod64.dll / dsufmod64.dll
 *   /DUFMOD_STATIC         static: links ufmod64_static.lib (WINMM)
 *   /DUFMOD_STATIC /DUFMOD_DS
 *                          static: links dsufmod64_static.lib (DirectSound)
 *
 * Usage:
 *   ufmodplay <file.xm> [options]
 *     --ds              use DirectSound (dynamic builds, or UFMOD_DS static)
 *     --noloop          play once
 *     --seconds N       exit after N seconds (0 = until key, default 0)
 *     --volume N        initial volume 0..25 (default 25)
 *     --dll path        explicit DLL path (dynamic builds)
 *
 * Keys while playing: SPACE pause/resume, +/- volume, Q/Esc quit.
 */
#define DIRECTSOUND_VERSION 0x0800
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <conio.h>
#include <io.h>

#if !defined(UFMOD_STATIC) || defined(UFMOD_DS)
#include <dsound.h>
#define HAVE_DS 1
#endif

#define XM_FILE   2
#define XM_NOLOOP 8

/* ---------------------------------------------------------------- API */

#ifdef UFMOD_STATIC
    #ifdef UFMOD_DS
        extern int  __stdcall uFMOD_DSPlaySong(void *, void *, int, void *);
    #else
        extern void *__stdcall uFMOD_PlaySong(void *, void *, int);
    #endif
    extern void      __stdcall uFMOD_Jump2Pattern(unsigned);
    extern void      __stdcall uFMOD_Pause(void);
    extern void      __stdcall uFMOD_Resume(void);
    extern unsigned  __stdcall uFMOD_GetTime(void);
    extern unsigned  __stdcall uFMOD_GetStats(void);
    extern unsigned  __stdcall uFMOD_GetRowOrder(void);
    extern char     *__stdcall uFMOD_GetTitle(void);
    extern void      __stdcall uFMOD_SetVolume(unsigned);
#endif

typedef struct {
    int  use_ds;
    void *(*play)(void *, void *, int);
    int   (*dsplay)(void *, void *, int, void *);
    void  (*jump)(unsigned);
    void  (*pause)(void);
    void  (*resume)(void);
    unsigned (*gettime)(void);
    unsigned (*getstats)(void);
    unsigned (*getrow)(void);
    char *(*gettitle)(void);
    void  (*setvol)(unsigned);
    HMODULE hdll;
} UF_API;

static void exe_dir(char *out, size_t n)
{
    GetModuleFileNameA(NULL, out, (DWORD)n);
    char *p = strrchr(out, '\\');
    if (p) *p = 0;
    else out[0] = 0;
}

static void api_static(UF_API *a)
{
    memset(a, 0, sizeof(*a));
#ifdef UFMOD_STATIC
    #ifdef UFMOD_DS
    a->use_ds = 1;
    a->dsplay = uFMOD_DSPlaySong;
    #else
    a->use_ds = 0;
    a->play = uFMOD_PlaySong;
    #endif
    a->jump    = uFMOD_Jump2Pattern;
    a->pause   = uFMOD_Pause;
    a->resume  = uFMOD_Resume;
    a->gettime = uFMOD_GetTime;
    a->getstats= uFMOD_GetStats;
    a->getrow  = uFMOD_GetRowOrder;
    a->gettitle= uFMOD_GetTitle;
    a->setvol  = uFMOD_SetVolume;
#else
    (void)a;
#endif
}

static int api_dynamic(UF_API *a, int ds, const char *dll_override, const char *dir)
{
#ifndef UFMOD_STATIC
    char path[MAX_PATH + 64];
    const char *name = ds ? "dsufmod64.dll" : "ufmod64.dll";
    HMODULE h = NULL;

    memset(a, 0, sizeof(*a));
    a->use_ds = ds;

    if (dll_override)
        h = LoadLibraryA(dll_override);
    if (!h && dir && dir[0]) {
        snprintf(path, sizeof(path), "%s\\%s", dir, name);
        h = LoadLibraryA(path);
    }
    if (!h && dir && dir[0]) {
        snprintf(path, sizeof(path), "%s\\..\\%s", dir, name);
        h = LoadLibraryA(path);
    }
    if (!h)
        h = LoadLibraryA(name);
    if (!h)
        return -1;

    a->hdll = h;
    if (ds)
        a->dsplay = (int (__stdcall *)(void *, void *, int, void *))
                    GetProcAddress(h, "uFMOD_DSPlaySong");
    else
        a->play = (void *(__stdcall *)(void *, void *, int))
                  GetProcAddress(h, "uFMOD_PlaySong");

    a->jump     = (void     (__stdcall *)(unsigned))GetProcAddress(h, "uFMOD_Jump2Pattern");
    a->pause    = (void     (__stdcall *)(void))    GetProcAddress(h, "uFMOD_Pause");
    a->resume   = (void     (__stdcall *)(void))    GetProcAddress(h, "uFMOD_Resume");
    a->gettime  = (unsigned (__stdcall *)(void))    GetProcAddress(h, "uFMOD_GetTime");
    a->getstats = (unsigned (__stdcall *)(void))    GetProcAddress(h, "uFMOD_GetStats");
    a->getrow   = (unsigned (__stdcall *)(void))    GetProcAddress(h, "uFMOD_GetRowOrder");
    a->gettitle = (char *   (__stdcall *)(void))    GetProcAddress(h, "uFMOD_GetTitle");
    a->setvol   = (void     (__stdcall *)(unsigned))GetProcAddress(h, "uFMOD_SetVolume");

    if ((ds && !a->dsplay) || (!ds && !a->play) || !a->gettime)
        return -2;
    return 0;
#else
    (void)a; (void)ds; (void)dll_override; (void)dir;
    return -3;
#endif
}

static void api_free(UF_API *a)
{
#ifndef UFMOD_STATIC
    if (a->hdll) FreeLibrary(a->hdll);
#endif
    a->hdll = NULL;
}

/* ------------------------------------------------------------ DirectSound */

#ifdef HAVE_DS
static IDirectSound8     *g_ds;
static IDirectSoundBuffer *g_buf;

static int ds_open(void)
{
    WAVEFORMATEX wf;
    DSBUFFERDESC bd;
    HRESULT hr;

    hr = DirectSoundCreate8(NULL, &g_ds, NULL);
    if (FAILED(hr)) { printf("DirectSoundCreate8 failed: %08lx\n", (unsigned long)hr); return -1; }

    hr = g_ds->lpVtbl->SetCooperativeLevel(g_ds, GetDesktopWindow(), DSSCL_PRIORITY);
    if (FAILED(hr)) { printf("SetCooperativeLevel failed: %08lx\n", (unsigned long)hr); return -1; }

    memset(&wf, 0, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 2;
    wf.nSamplesPerSec = 48000;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 4;
    wf.nAvgBytesPerSec = 48000 * 4;

    memset(&bd, 0, sizeof(bd));
    bd.dwSize = sizeof(bd);
    bd.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLVOLUME;
    bd.dwBufferBytes = 1024u * 16u * 4u;   /* FSOUND_BlockSize * totalblocks * 4 */
    bd.lpwfxFormat = &wf;

    hr = g_ds->lpVtbl->CreateSoundBuffer(g_ds, &bd, &g_buf, NULL);
    if (FAILED(hr)) { printf("CreateSoundBuffer failed: %08lx\n", (unsigned long)hr); return -1; }
    return 0;
}

static void ds_close(void)
{
    if (g_buf) { g_buf->lpVtbl->Release(g_buf); g_buf = NULL; }
    if (g_ds)  { g_ds->lpVtbl->Release(g_ds);   g_ds  = NULL; }
}
#endif

/* ---------------------------------------------------------------- main */

static void usage(void)
{
    printf("uFMOD x64 player\n"
           "usage: ufmodplay <file.xm> [options]\n"
           "  --ds            use DirectSound\n"
           "  --noloop        play once\n"
           "  --seconds N     exit after N seconds (0 = until key)\n"
           "  --volume N      initial volume 0..25 (default 25)\n"
           "  --dll path      explicit DLL path (dynamic builds)\n"
           "keys: SPACE pause/resume, +/- volume, Q/Esc quit\n");
}

int main(int argc, char **argv)
{
    const char *file = NULL, *dll = NULL;
    int ds = 0, noloop = 0, seconds = 0, vol = 25;
    char dir[MAX_PATH];

    setvbuf(stdout, NULL, _IONBF, 0);

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--ds")) ds = 1;
        else if (!strcmp(argv[i], "--noloop")) noloop = 1;
        else if (!strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--volume") && i + 1 < argc) vol = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--dll") && i + 1 < argc) dll = argv[++i];
        else if (argv[i][0] != '-' && !file) file = argv[i];
        else { usage(); return 1; }
    }

#ifdef UFMOD_STATIC
    #ifdef UFMOD_DS
    ds = 1;                     /* this build is DirectSound-only */
    #endif
#endif

    if (!file) {
        usage();
        if (_isatty(_fileno(stdin))) {
            printf("Press Enter to close...");
            getchar();
        }
        return 1;
    }
    if (vol < 0) vol = 0;
    if (vol > 25) vol = 25;

#ifdef UFMOD_STATIC
    if (ds) dll = NULL;
#endif

#ifndef HAVE_DS
    if (ds) {
        printf("this build has no DirectSound support\n");
        return 1;
    }
#endif

    exe_dir(dir, sizeof(dir));

    UF_API api;
#ifdef UFMOD_STATIC
    api_static(&api);
#else
    int lr = api_dynamic(&api, ds, dll, dir);
    if (lr) {
        printf("cannot load %s (error %d)\n", ds ? "dsufmod64.dll" : "ufmod64.dll", lr);
        return 1;
    }
#endif

#ifdef HAVE_DS
    if (ds && ds_open() != 0) {
        api_free(&api);
        return 1;
    }
#endif

    int flags = XM_FILE | (noloop ? XM_NOLOOP : 0);
    int ok;
#ifdef HAVE_DS
    if (ds)
        ok = (api.dsplay((void *)file, 0, flags, g_buf) > 0);
    else
#endif
        ok = (api.play((void *)file, 0, flags) != NULL);

    if (!ok) {
        printf("cannot play: %s\n", file);
#ifdef HAVE_DS
        if (ds) ds_close();
#endif
        api_free(&api);
        return 2;
    }

    if (api.setvol) api.setvol((unsigned)vol);

    const char *title = api.gettitle ? api.gettitle() : NULL;
    printf("playing : %s\n", file);
    printf("title   : %s\n", title ? title : "(no title)");
    printf("driver  : %s\n", ds ? "DirectSound" : "WINMM");

    int paused = 0;
    ULONGLONG start = GetTickCount64();
    ULONGLONG next_print = 0;
    int is_tty = _isatty(_fileno(stdin));

    for (;;) {
        Sleep(50);
        ULONGLONG now = GetTickCount64();
        ULONGLONG elapsed = now - start;

        if (seconds > 0 && elapsed >= (ULONGLONG)seconds * 1000)
            break;

        if (is_tty && _kbhit()) {
            int ch = _getch();
            if (ch == 0 || ch == 224) { _getch(); continue; }   /* extended key */
            if (ch == ' ') {
                paused = !paused;
                if (paused) { if (api.pause) api.pause(); }
                else        { if (api.resume) api.resume(); }
            } else if (ch == '+' || ch == '=') {
                if (vol < 25) vol++;
                if (api.setvol) api.setvol((unsigned)vol);
            } else if (ch == '-' || ch == '_') {
                if (vol > 0) vol--;
                if (api.setvol) api.setvol((unsigned)vol);
            } else if (ch == 'q' || ch == 'Q' || ch == 27) {
                break;
            }
        }

        if (now >= next_print) {
            unsigned t  = api.gettime ? api.gettime() : 0;
            unsigned ro = api.getrow ? api.getrow() : 0;
            unsigned st = api.getstats ? api.getstats() : 0;
            printf("\r%8.2fs  order %02u row %02u  L %5u R %5u  vol %2d  %-7s   ",
                   t / 1000.0, (ro >> 16) & 0xff, ro & 0xff,
                   (st >> 16) & 0xffff, st & 0xffff, vol,
                   paused ? "PAUSED" : "playing");
            next_print = now + 200;
        }
    }
    printf("\n");

    if (ds) api.dsplay(0, 0, 0, 0);
    else    api.play(0, 0, 0);

#ifdef HAVE_DS
    if (ds) ds_close();
#endif
    api_free(&api);
    return 0;
}
