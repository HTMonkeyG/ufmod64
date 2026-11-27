/* playoal64.c - uFMOD x64 OpenAL test host
 *
 * usage: playoal64 <oalufmod64.dll> <file.xm> [seconds]
 *
 * OpenAL32.dll must be next to this executable (or in the DLL search path).
 * By default the OpenAL Soft "null" backend is selected so the test runs
 * without audio hardware; set OAL_REAL=1 to use the real default device.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define XM_FILE 2

typedef int  (__stdcall *PFN_OALPLAY)(void *, void *, int, unsigned);
typedef void (__stdcall *PFN_VOID)(void);
typedef void (__stdcall *PFN_SETVOL)(unsigned);
typedef unsigned (__stdcall *PFN_UINT)(void);
typedef char *(__stdcall *PFN_TITLE)(void);

typedef void *(__cdecl *PFN_ALC_OPEN_DEVICE)(const char *);
typedef void *(__cdecl *PFN_ALC_CREATE_CONTEXT)(void *, const int *);
typedef char  (__cdecl *PFN_ALC_MAKE_CONTEXT_CURRENT)(void *);
typedef void  (__cdecl *PFN_AL_GEN_SOURCES)(int, unsigned *);
typedef void  (__cdecl *PFN_AL_DELETE_SOURCES)(int, const unsigned *);
typedef char  (__cdecl *PFN_ALC_DESTROY_CONTEXT)(void *);
typedef char  (__cdecl *PFN_ALC_CLOSE_DEVICE)(void *);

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
    const char *dll = argc > 1 ? argv[1] : "oalufmod64.dll";
    const char *xm  = argc > 2 ? argv[2] : "mini.xm";
    int seconds     = argc > 3 ? atoi(argv[3]) : 2;

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    AddVectoredExceptionHandler(1, crash_handler);

    if (!getenv("OAL_REAL"))
        SetEnvironmentVariableA("ALSOFT_DRIVERS", "null");

    HMODULE oal = LoadLibraryA("OpenAL32.dll");
    if (!oal) {
        printf("OpenAL32.dll not available (error %lu) - SKIP\n", GetLastError());
        return 0;
    }

    PFN_ALC_OPEN_DEVICE open_dev =
        (PFN_ALC_OPEN_DEVICE)GetProcAddress(oal, "alcOpenDevice");
    PFN_ALC_CREATE_CONTEXT create_ctx =
        (PFN_ALC_CREATE_CONTEXT)GetProcAddress(oal, "alcCreateContext");
    PFN_ALC_MAKE_CONTEXT_CURRENT make_ctx =
        (PFN_ALC_MAKE_CONTEXT_CURRENT)GetProcAddress(oal, "alcMakeContextCurrent");
    PFN_AL_GEN_SOURCES gen_src =
        (PFN_AL_GEN_SOURCES)GetProcAddress(oal, "alGenSources");
    PFN_AL_DELETE_SOURCES del_src =
        (PFN_AL_DELETE_SOURCES)GetProcAddress(oal, "alDeleteSources");
    PFN_ALC_DESTROY_CONTEXT destroy_ctx =
        (PFN_ALC_DESTROY_CONTEXT)GetProcAddress(oal, "alcDestroyContext");
    PFN_ALC_CLOSE_DEVICE close_dev =
        (PFN_ALC_CLOSE_DEVICE)GetProcAddress(oal, "alcCloseDevice");

    if (!open_dev || !create_ctx || !make_ctx || !gen_src || !del_src ||
        !destroy_ctx || !close_dev) {
        printf("OpenAL32.dll is missing required symbols - SKIP\n");
        return 0;
    }

    void *dev = open_dev(NULL);
    if (!dev) { printf("alcOpenDevice failed\n"); return 1; }
    void *ctx = create_ctx(dev, NULL);
    if (!ctx) { printf("alcCreateContext failed\n"); return 1; }
    make_ctx(ctx);

    unsigned src = 0;
    gen_src(1, &src);
    if (!src) { printf("alGenSources failed\n"); return 1; }

    HMODULE h = LoadLibraryA(dll);
    if (!h) { printf("LoadLibrary(%s) failed: %lu\n", dll, GetLastError()); return 1; }
    g_hmod = h;

    PFN_OALPLAY play = (PFN_OALPLAY)GetProcAddress(h, "uFMOD_OALPlaySong");
    PFN_VOID   pause = (PFN_VOID)  GetProcAddress(h, "uFMOD_Pause");
    PFN_VOID   resume= (PFN_VOID)  GetProcAddress(h, "uFMOD_Resume");
    PFN_SETVOL setvol= (PFN_SETVOL)GetProcAddress(h, "uFMOD_SetVolume");
    PFN_UINT   gettime=(PFN_UINT)  GetProcAddress(h, "uFMOD_GetTime");
    PFN_UINT   getrow=(PFN_UINT)   GetProcAddress(h, "uFMOD_GetRowOrder");
    PFN_TITLE  title = (PFN_TITLE) GetProcAddress(h, "uFMOD_GetTitle");
    g_dbg  = (PFN_UINT)GetProcAddress(h, "uFMOD_Debug");
    g_dbg2 = (PFN_UINT)GetProcAddress(h, "uFMOD_Debug2");

    if (!play || !gettime) { printf("missing exports\n"); return 1; }

    printf("dll      : %s\n", dll);
    printf("track    : %s\n", xm);
    printf("source   : %u\n", src);

    int r = play((void *)xm, 0, XM_FILE, src);
    printf("OALPlay  : %d (0x%08x)\n", r, (unsigned)r);
    if (!r) { printf("playback failed\n"); return 2; }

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
    if (setvol) setvol(20);
    Sleep(seconds * 1000);
    printf("time     : %u ms\n", gettime());
    printf("row/order: %04x\n", getrow ? getrow() : 0);

    printf("-- stop --\n");
    play(0, 0, 0, 0);

    del_src(1, &src);
    make_ctx(NULL);
    destroy_ctx(ctx);
    close_dev(dev);
    FreeLibrary(h);
    FreeLibrary(oal);
    return 0;
}
