; FASM64.ASM
; ----------
; uFMOD x64 port - FASM (MS64 COFF) wrapper / configuration.
;
; Build variants: include this file from a small source that defines
;   UF_OUTPUT equ WINMM | DIRECTSOUND | OPENAL
; e.g. src/fasm/build_winmm.asm.
;
; The common sources are translated from the MASM originals by
; tools/masm2nasm.py --dialect fasm (IF/ENDIF -> if/end if, PUBLIC ->
; public, PTR removed, st(0) -> st0, LEA operands bracketed).  The
; generated files are checked in; regenerate them after editing the
; MASM sources.

format MS64 COFF

; ---------------------------------------------------------------- CONFIG
if UF_OUTPUT eq WINMM
    DRIVER_WINMM       = 1
    DRIVER_DIRECTSOUND = 0
    DRIVER_OPENAL      = 0
else
    if UF_OUTPUT eq DIRECTSOUND
        DRIVER_WINMM       = 0
        DRIVER_DIRECTSOUND = 1
        DRIVER_OPENAL      = 0
    else
        if UF_OUTPUT eq OPENAL
            DRIVER_WINMM       = 0
            DRIVER_DIRECTSOUND = 0
            DRIVER_OPENAL      = 1
        else
            display 'UF_OUTPUT not specified (defaulting to WINMM)',13,10
            DRIVER_WINMM       = 1
            DRIVER_DIRECTSOUND = 0
            DRIVER_OPENAL      = 0
        end if
    end if
end if

FSOUND_MixRate equ 48000
FREQ_40HZ_p    equ 1B4E8h
FREQ_40HZ_f    equ 369D00h

if DRIVER_WINMM
uF_WMMBlock_lpData          equ 0
uF_WMMBlock_dwBufferLength  equ 8
uF_WMMBlock_dwBytesRecorded equ 12
uF_WMMBlock_dwUser          equ 16
uF_WMMBlock_dwFlags         equ 24
uF_WMMBlock_dwLoops         equ 28
uF_WMMBlock_lpNext          equ 32
uF_WMMBlock_Reserved        equ 40
uF_WMMBlock_size            equ 48
end if

; Volume ramping: STRONG (matches the default 32-bit build)
RAMP_NONE       equ 0
volumerampsteps equ 128
volumeramps_pow equ 7

UCODE          equ 0
BENCHMARK_ON   equ 0
CHK4VALIDITY   equ 1
PBASIC         equ 0
VB6            equ 0
EBASIC         equ 0
BLITZMAX       equ 0
FMT_DLL        equ 1

include 'eff.inc'
include 'equs64.inc'

; --------------------------------------------------------------- IMPORTS
extrn HeapAlloc
extrn HeapCreate
extrn HeapDestroy
extrn CreateThread
extrn SetThreadPriority
extrn WaitForSingleObject
extrn CloseHandle
extrn Sleep
extrn GetModuleHandleA

if DRIVER_WINMM
    extrn waveOutOpen
    extrn waveOutClose
    extrn waveOutPrepareHeader
    extrn waveOutUnprepareHeader
    extrn waveOutWrite
    extrn waveOutReset
    extrn waveOutGetPosition
end if

if DRIVER_OPENAL
    extrn alBufferData
    extrn alDeleteBuffers
    extrn alGenBuffers
    extrn alGetError
    extrn alGetSourcei
    extrn alSourcei
    extrn alSourcePlay
    extrn alSourceQueueBuffers
    extrn alSourceStop
    extrn alSourceUnqueueBuffers
end if

if XM_FILE_ON
    if UCODE
        extrn CreateFileW
    else
        extrn CreateFileA
    end if
    extrn ReadFile
    extrn SetFilePointer
end if

if XM_RC_ON
    extrn FindResourceA
    extrn LoadResource
    extrn SizeofResource
end if

; --------------------------------------------------------------- MACROS
macro EXPORTcc flag*, symbol* {
    if flag
        public symbol
        symbol:
    end if
}

; ------------------------------------------------------------------ DATA
section '.data' data readable writeable align 16
if VIBRATO_OR_TREMOLO
sin127 db 00h,0Ch,19h,25h,31h,3Ch,47h,51h,5Ah,62h,6Ah,70h,75h,7Ah,7Dh,7Eh
       db 7Fh,7Eh,7Dh,7Ah,75h,70h,6Ah,62h,5Ah,51h,47h,3Ch,31h,25h,19h,0Ch
end if
if INSTRUMENTVIBRATO_ON
sin64  db 00h,02h,03h,05h,06h,08h,09h,0Bh,0Ch,0Eh,10h,11h,13h,14h,16h,17h
       db 18h,1Ah,1Bh,1Dh,1Eh,20h,21h,22h,24h,25h,26h,27h,29h,2Ah,2Bh,2Ch
       db 2Dh,2Eh,2Fh,30h,31h,32h,33h,34h,35h,36h,37h,38h,38h,39h,3Ah,3Bh
       db 3Bh,3Ch,3Ch,3Dh,3Dh,3Eh,3Eh,3Eh,3Fh,3Fh,3Fh,40h,40h,40h,40h,40h
end if
if AMIGAPERIODS_ON
f0_0833 dd 8.3333336e-2
f13_375 dd 1.3375e1
end if
f0_0013 dd 1.302083375e-3
f8363_0 dd 8.3630004275e3

if VOL_CONTROL_ON
vol_scale dw 1,130,164,207,260,328,413,519,654,823,1036,1305,1642,2068
          dw 2603,3277,4125,5193,6538,8231,10362,13045,16423,20675,26029,32768
end if

if DRIVER_WINMM
; WAVEFORMATEX: PCM, 2 ch, 48 kHz, 16 bit
pcm dw 1, 2
    dd FSOUND_MixRate, FSOUND_MixRate*4
    dw 4, 16, 0
end if

; ------------------------------------------------------------------- BSS
section '.bss' readable writeable align 16
align 16
_mod            rb uF_MOD_alloc
align 16
mmt             rb 16
hHeap           rq 1
hThread         rq 1
hWaveOut        rq 1
hFile           rq 1
uFMOD_FillBlk   rd 1
SW_Exit         rd 1
align 16
MixBuf          rb FSOUND_BlockSize*8
ufmod_noloop    rb 1
ufmod_pause_    rb 1
align 4
mix_endflag     rw 1
mix_count       rd 1
mix_count_before rd 1
mix_ramp_left   rd 1
mix_ramp_right  rd 1
; memory/file/resource state
mmf_len         rd 1
mmf_pos         rd 1
align 8
mmf_ptr         rq 1
mmf_module      rq 1
mmf_cache       rd 1
; public callbacks
align 8
uFMOD_fopen     rq 1
uFMOD_fread     rq 1
uFMOD_fclose    rq 1
ufmod_vol       rd 1
; DirectSound scratch
align 8
ds_ptr1         rq 1
ds_bytes1       rd 1
ds_playcursor   rd 1
if DRIVER_WINMM
databuf         rd FSOUND_BufferSize
align 16
MixBlock        rb uF_WMMBlock_size
end if
if DRIVER_OPENAL
databuf         rd totalblocks
oal_bufid       rd 1
oal_value       rd 1
end if
if INFO_API_ON
RealBlock       rd 1
time_ms         rd 1
tInfo           rb uF_STATS_size*totalblocks
szTtl           rb 64
end if
align 16
DummySamp       rb uF_SAMP_size

; ------------------------------------------------------------------ CODE
section '.text' code readable executable align 16
include 'core64_fasm.inc'
include 'ufmod64_fasm.inc'
