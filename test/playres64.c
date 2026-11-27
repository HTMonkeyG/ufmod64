/* playres64.c - uFMOD x64 resource-loading test (WINMM build) */
#include <windows.h>
#include <stdio.h>

typedef void *(__stdcall *PFN_PLAY)(void *, void *, int);
typedef unsigned (__stdcall *PFN_UINT)(void);
typedef char *(__stdcall *PFN_TITLE)(void);

int main(int argc, char **argv)
{
    const char *dll = argc > 1 ? argv[1] : "ufmod64.dll";
    HMODULE h = LoadLibraryA(dll);
    if (!h) { printf("LoadLibrary(%s) failed %lu\n", dll, GetLastError()); return 1; }

    PFN_PLAY play = (PFN_PLAY)GetProcAddress(h, "uFMOD_PlaySong");
    PFN_UINT gettime = (PFN_UINT)GetProcAddress(h, "uFMOD_GetTime");
    PFN_TITLE title = (PFN_TITLE)GetProcAddress(h, "uFMOD_GetTitle");
    if (!play) { printf("missing export\n"); return 1; }

    HMODULE self = GetModuleHandleA(NULL);
    void *r = play((void *)"MINI", (void *)self, 0 /*XM_RESOURCE*/);
    printf("PlayRes  : %p\n", r);
    if (!r) return 2;

    Sleep(500);
    printf("title    : %s\n", title ? title() : "(none)");
    printf("time     : %u ms\n", gettime ? gettime() : 0);
    Sleep(500);
    printf("time     : %u ms\n", gettime ? gettime() : 0);
    play(0, 0, 0);
    FreeLibrary(h);
    return 0;
}
