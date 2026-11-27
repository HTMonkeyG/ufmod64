/* play64.c - minimal uFMOD x64 test host (WINMM build)
 *
 * usage: play64 <dll> <file.xm> [seconds]
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define XM_FILE 2

typedef void *(__stdcall *PFN_PLAY)(void *, void *, int);
typedef void  (__stdcall *PFN_VOID)(void);
typedef void  (__stdcall *PFN_SETVOL)(unsigned);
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
        fprintf(stderr, "CRASH code=%08lx addr=%p rva=%llx  play=%08x  load=%08x\n",
                (unsigned long)c, (void *)a, (unsigned long long)(a - b),
                g_dbg ? g_dbg() : 0, g_dbg2 ? g_dbg2() : 0);
        CONTEXT *ctx = ep->ContextRecord;
        fprintf(stderr, "  rax=%p rbx=%p rcx=%p rdx=%p rsi=%p rdi=%p rbp=%p rsp=%p\n"
                        "  r8=%p r9=%p r10=%p r11=%p r12=%p r13=%p r14=%p r15=%p\n",
                (void *)ctx->Rax, (void *)ctx->Rbx, (void *)ctx->Rcx, (void *)ctx->Rdx,
                (void *)ctx->Rsi, (void *)ctx->Rdi, (void *)ctx->Rbp, (void *)ctx->Rsp,
                (void *)ctx->R8, (void *)ctx->R9, (void *)ctx->R10, (void *)ctx->R11,
                (void *)ctx->R12, (void *)ctx->R13, (void *)ctx->R14, (void *)ctx->R15);
        fflush(stderr);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    AddVectoredExceptionHandler(1, crash_handler);
    const char *dll = argc > 1 ? argv[1] : "ufmod64.dll";
    const char *xm  = argc > 2 ? argv[2] : "mini.xm";
    int seconds     = argc > 3 ? atoi(argv[3]) : 2;

    HMODULE h = LoadLibraryA(dll);
    if (!h) {
        printf("LoadLibrary(%s) failed: %lu\n", dll, GetLastError());
        return 1;
    }
    g_hmod = h;
    printf("dll base : %p\n", h);

    PFN_PLAY  play    = (PFN_PLAY)  GetProcAddress(h, "uFMOD_PlaySong");
    PFN_VOID  pause   = (PFN_VOID)  GetProcAddress(h, "uFMOD_Pause");
    PFN_VOID  resume  = (PFN_VOID)  GetProcAddress(h, "uFMOD_Resume");
    PFN_SETVOL setvol = (PFN_SETVOL)GetProcAddress(h, "uFMOD_SetVolume");
    PFN_UINT  gettime = (PFN_UINT)  GetProcAddress(h, "uFMOD_GetTime");
    PFN_UINT  getrow  = (PFN_UINT)  GetProcAddress(h, "uFMOD_GetRowOrder");
    PFN_UINT  getstat = (PFN_UINT)  GetProcAddress(h, "uFMOD_GetStats");
    PFN_TITLE gettitle= (PFN_TITLE) GetProcAddress(h, "uFMOD_GetTitle");
    PFN_SETVOL jump   = (PFN_SETVOL)GetProcAddress(h, "uFMOD_Jump2Pattern");

    PFN_UINT  debug   = (PFN_UINT)  GetProcAddress(h, "uFMOD_Debug");
    PFN_UINT  debug2  = (PFN_UINT)  GetProcAddress(h, "uFMOD_Debug2");
    g_dbg = debug;
    g_dbg2 = debug2;

    if (!play || !gettime) {
        printf("missing exports\n");
        return 1;
    }

    printf("dll      : %s\n", dll);
    printf("track    : %s\n", xm);

    void *r;
    unsigned char *buf = NULL;
    size_t msize = 0;
    int flags = (argc > 5 && strcmp(argv[5], "noloop") == 0) ? 8 : 0;
    if (argc > 4 && strcmp(argv[4], "mem") == 0) {
        FILE *f = fopen(xm, "rb");
        if (!f) { printf("cannot open xm\n"); return 1; }
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        fseek(f, 0, SEEK_SET);
        buf = (unsigned char *)malloc(n);
        if (fread(buf, 1, n, f) != (size_t)n) { printf("short read\n"); return 1; }
        fclose(f);
        msize = (size_t)n;
        r = play(buf, (void *)(INT_PTR)msize, 1 | flags /*XM_MEMORY*/);
    } else {
        r = play((void *)xm, 0, XM_FILE | flags);
    }
    printf("PlaySong : %p\n", r);
    if (!r) {
        unsigned d = debug ? debug() : 0;
        unsigned d2 = debug2 ? debug2() : 0;
        printf("playback failed (stage=%u value=%u) load(stage=%x value=%u)\n",
               d & 0xffff, d >> 16, d2 & 0xffff, d2 >> 16);
        return 2;
    }

    Sleep(400);
    printf("title    : %s\n", gettitle ? gettitle() : "(no title api)");
    printf("time     : %u ms\n", gettime ? gettime() : 0);
    printf("row/order: %04x\n", getrow ? getrow() : 0);
    printf("stats    : %04x\n", getstat ? getstat() : 0);

    if (pause && resume) {
        printf("-- pause --\n");
        pause();
        unsigned t1 = gettime();
        Sleep(500);
        unsigned t2 = gettime();
        printf("time while paused: %u -> %u\n", t1, t2);
        resume();
    }

    if (setvol)
        setvol(12);

    Sleep(seconds * 1000);
    printf("time     : %u ms\n", gettime());
    printf("row/order: %04x\n", getrow ? getrow() : 0);
    printf("stats    : %04x\n", getstat ? getstat() : 0);

    printf("-- stop --\n");
    play(0, 0, 0);

    /* replay in the same process: checks FreeSong/heap re-creation */
    printf("-- replay --\n");
    if (buf)
        r = play(buf, (void *)(INT_PTR)msize, 1 | flags);
    else
        r = play((void *)xm, 0, XM_FILE | flags);
    printf("PlaySong2: %p\n", r);
    if (r) {
        Sleep(300);
        if (jump) { printf("-- jump(1) --\n"); jump(1); }
        if (setvol) setvol(20);
        Sleep(400);
        printf("time2    : %u ms\n", gettime());
        printf("row2     : %04x\n", getrow ? getrow() : 0);
        play(0, 0, 0);
    }

    FreeLibrary(h);
    return 0;
}
