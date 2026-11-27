/* playds64.c - uFMOD x64 DirectSound test host
 *
 * usage: playds64 <dsufmod64.dll> <file.xm> [seconds]
 */
#define DIRECTSOUND_VERSION 0x0800
#include <windows.h>
#include <dsound.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define XM_FILE 2
#define BUF_BYTES (1024 * 16 * 4)   /* FSOUND_BlockSize*4*totalblocks */

typedef int  (__stdcall *PFN_DSPLAY)(void *, void *, int, void *);
typedef void (__stdcall *PFN_VOID)(void);
typedef unsigned (__stdcall *PFN_UINT)(void);
typedef char *(__stdcall *PFN_TITLE)(void);

static PFN_UINT g_dbg, g_dbg2;
static HMODULE g_hmod;

static LONG CALLBACK crash_handler(EXCEPTION_POINTERS *ep)
{
    DWORD c = ep->ExceptionRecord->ExceptionCode;
    if (c == EXCEPTION_ACCESS_VIOLATION || c == EXCEPTION_ILLEGAL_INSTRUCTION ||
        c == EXCEPTION_INT_DIVIDE_BY_ZERO || c == EXCEPTION_PRIV_INSTRUCTION) {
        ULONG_PTR a = (ULONG_PTR)ep->ExceptionRecord->ExceptionAddress;
        ULONG_PTR b = (ULONG_PTR)g_hmod;
        fprintf(stderr, "CRASH code=%08lx addr=%p rva=%llx play=%08x load=%08x\n",
                (unsigned long)c, (void *)a, (unsigned long long)(a - b),
                g_dbg ? g_dbg() : 0, g_dbg2 ? g_dbg2() : 0);
        fflush(stderr);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

int main(int argc, char **argv)
{
    const char *dll = argc > 1 ? argv[1] : "dsufmod64.dll";
    const char *xm  = argc > 2 ? argv[2] : "mini.xm";
    int seconds     = argc > 3 ? atoi(argv[3]) : 2;

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    AddVectoredExceptionHandler(1, crash_handler);

    HMODULE h = LoadLibraryA(dll);
    if (!h) { printf("LoadLibrary failed %lu\n", GetLastError()); return 1; }
    g_hmod = h;

    PFN_DSPLAY dsplay = (PFN_DSPLAY)GetProcAddress(h, "uFMOD_DSPlaySong");
    PFN_VOID   pause  = (PFN_VOID)  GetProcAddress(h, "uFMOD_Pause");
    PFN_VOID   resume = (PFN_VOID)  GetProcAddress(h, "uFMOD_Resume");
    PFN_UINT   gettime= (PFN_UINT)  GetProcAddress(h, "uFMOD_GetTime");
    PFN_UINT   getrow = (PFN_UINT)  GetProcAddress(h, "uFMOD_GetRowOrder");
    PFN_TITLE  title  = (PFN_TITLE) GetProcAddress(h, "uFMOD_GetTitle");
    g_dbg  = (PFN_UINT)GetProcAddress(h, "uFMOD_Debug");
    g_dbg2 = (PFN_UINT)GetProcAddress(h, "uFMOD_Debug2");

    if (!dsplay || !gettime) { printf("missing exports\n"); return 1; }

    IDirectSound8 *ds = NULL;
    HRESULT hr = DirectSoundCreate8(NULL, &ds, NULL);
    printf("DirectSoundCreate8: %08lx\n", (unsigned long)hr);
    if (FAILED(hr)) return 1;

    hr = ds->lpVtbl->SetCooperativeLevel(ds, GetDesktopWindow(), DSSCL_PRIORITY);
    printf("SetCooperativeLevel: %08lx\n", (unsigned long)hr);

    WAVEFORMATEX wf;
    memset(&wf, 0, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 2;
    wf.nSamplesPerSec = 48000;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 4;
    wf.nAvgBytesPerSec = 48000 * 4;
    wf.cbSize = 0;

    DSBUFFERDESC bd;
    memset(&bd, 0, sizeof(bd));
    bd.dwSize = sizeof(bd);
    bd.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLVOLUME;
    bd.dwBufferBytes = BUF_BYTES;
    bd.lpwfxFormat = &wf;

    IDirectSoundBuffer *buf = NULL;
    hr = ds->lpVtbl->CreateSoundBuffer(ds, &bd, &buf, NULL);
    printf("CreateSoundBuffer: %08lx\n", (unsigned long)hr);
    if (FAILED(hr)) return 1;

    printf("dll      : %s\n", dll);
    printf("track    : %s\n", xm);
    int r = dsplay((void *)xm, 0, XM_FILE, buf);
    printf("DSPlaySong: %d (0x%08x)\n", r, (unsigned)r);
    if (r < 0) return 2;

    Sleep(500);
    printf("title    : %s\n", title ? title() : "(none)");
    printf("time     : %u ms\n", gettime());
    printf("row/order: %04x\n", getrow ? getrow() : 0);

    if (pause && resume) {
        pause();
        unsigned t1 = gettime();
        Sleep(400);
        printf("paused time: %u -> %u\n", t1, gettime());
        resume();
    }
    Sleep(seconds * 1000);
    printf("time     : %u ms\n", gettime());
    printf("row/order: %04x\n", getrow ? getrow() : 0);

    printf("-- stop --\n");
    hr = dsplay(0, 0, 0, 0);
    printf("stop hr  : %d (0x%08x)\n", hr, (unsigned)hr);

    buf->lpVtbl->Release(buf);
    ds->lpVtbl->Release(ds);
    FreeLibrary(h);
    return 0;
}
