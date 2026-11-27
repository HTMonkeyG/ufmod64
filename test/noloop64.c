/* noloop64.c - verify XM_NOLOOP stops playback at the end of the song */
#include <windows.h>
#include <stdio.h>

#define XM_FILE 2
#define XM_NOLOOP 8

typedef void *(__stdcall *PFN_PLAY)(void *, void *, int);
typedef void  (__stdcall *PFN_UINTARG)(unsigned);
typedef unsigned (__stdcall *PFN_UINT)(void);

int main(int argc, char **argv)
{
    const char *dll = argc > 1 ? argv[1] : "ufmod64.dll";
    const char *xm  = argc > 2 ? argv[2] : "mini.xm";
    HMODULE h = LoadLibraryA(dll);
    if (!h) { printf("LoadLibrary(%s) failed %lu\n", dll, GetLastError()); return 1; }
    PFN_PLAY play = (PFN_PLAY)GetProcAddress(h, "uFMOD_PlaySong");
    PFN_UINTARG jump = (PFN_UINTARG)GetProcAddress(h, "uFMOD_Jump2Pattern");
    PFN_UINT gettime = (PFN_UINT)GetProcAddress(h, "uFMOD_GetTime");
    if (!play || !jump || !gettime) { printf("missing export\n"); return 1; }

    void *r = play((void *)xm, 0, XM_FILE | XM_NOLOOP);
    printf("play: %p\n", r);
    if (!r) return 2;

    Sleep(300);
    printf("jump to last order\n");
    jump(31);                    /* last order; song should end after it */

    Sleep(3000);
    unsigned t1 = gettime();
    Sleep(3000);
    unsigned t2 = gettime();
    printf("time after end: %u -> %u  (%s)\n", t1, t2,
           t1 == t2 ? "STOPPED" : "still running");
    play(0, 0, 0);
    FreeLibrary(h);
    return t1 == t2 ? 0 : 3;
}
