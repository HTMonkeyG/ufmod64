; MASM64.ASM
; ----------
; uFMOD x64 port - ML64 wrapper / configuration.
;
; Build variants:
;   ml64 /DWINMM       -> WINMM driver, exports uFMOD_*
;   ml64 /DDIRECTSOUND -> DirectSound driver, exports uFMOD_DS*
;   ml64 /DOPENAL      -> OpenAL driver, exports uFMOD_OAL*
;
; The port targets Windows x64 (Microsoft x64 calling convention).
; Original uFMOD (c) 2005-2008 Asterix and Quantum.

option casemap:none

; ---------------------------------------------------------------- CONFIG
DRIVER_WINMM       = 0
DRIVER_DIRECTSOUND = 0
DRIVER_OPENAL      = 0
IFDEF WINMM
    DRIVER_WINMM = 1
ELSE
    IFDEF DIRECTSOUND
        DRIVER_DIRECTSOUND = 1
    ELSE
        IFDEF OPENAL
            DRIVER_OPENAL = 1
        ELSE
            DRIVER_WINMM = 1
        ENDIF
    ENDIF
ENDIF

; Mix rate (only 48000 is wired for the initial port; the original
; 22050/44100 values are kept here for reference).
FSOUND_MixRate EQU 48000
FREQ_40HZ_p    EQU 1B4E8h
FREQ_40HZ_f    EQU 369D00h

; WAVEHDR layout on x64 (pointer fields are 8 bytes)
IF DRIVER_WINMM
uF_WMMBlock_lpData          EQU 0
uF_WMMBlock_dwBufferLength  EQU 8
uF_WMMBlock_dwBytesRecorded EQU 12
uF_WMMBlock_dwUser          EQU 16
uF_WMMBlock_dwFlags         EQU 24
uF_WMMBlock_dwLoops         EQU 28
uF_WMMBlock_lpNext          EQU 32
uF_WMMBlock_Reserved        EQU 40
uF_WMMBlock_size            EQU 48
ENDIF

; Volume ramping: STRONG (matches the default 32-bit build)
RAMP_NONE       EQU 0
volumerampsteps EQU 128
volumeramps_pow EQU 7

UCODE          EQU 0      ; ANSI strings (CreateFileA / byte title)
BENCHMARK_ON   EQU 0
CHK4VALIDITY   EQU 1
PBASIC         EQU 0
VB6            EQU 0
EBASIC         EQU 0
BLITZMAX       EQU 0
FMT_DLL        EQU 1

include eff.inc
include equs64.inc

; --------------------------------------------------------------- IMPORTS
extern HeapAlloc:PROC
extern HeapCreate:PROC
extern HeapDestroy:PROC
extern CreateThread:PROC
extern SetThreadPriority:PROC
extern WaitForSingleObject:PROC
extern CloseHandle:PROC
extern Sleep:PROC
extern GetModuleHandleA:PROC

IF DRIVER_WINMM
    extern waveOutOpen:PROC
    extern waveOutClose:PROC
    extern waveOutPrepareHeader:PROC
    extern waveOutUnprepareHeader:PROC
    extern waveOutWrite:PROC
    extern waveOutReset:PROC
    extern waveOutGetPosition:PROC
ENDIF

IF DRIVER_OPENAL
    extern alBufferData:PROC
    extern alDeleteBuffers:PROC
    extern alGenBuffers:PROC
    extern alGetError:PROC
    extern alGetSourcei:PROC
    extern alSourcei:PROC
    extern alSourcePlay:PROC
    extern alSourceQueueBuffers:PROC
    extern alSourceStop:PROC
    extern alSourceUnqueueBuffers:PROC
ENDIF

IF XM_FILE_ON
    IF UCODE
        extern CreateFileW:PROC
    ELSE
        extern CreateFileA:PROC
    ENDIF
    extern ReadFile:PROC
    extern SetFilePointer:PROC
ENDIF

IF XM_RC_ON
    extern FindResourceA:PROC
    extern LoadResource:PROC
    extern SizeofResource:PROC
ENDIF

; ------------------------------------------------------------- MACROS
; Emit an exported entry point only for the selected driver.
EXPORTcc MACRO flag:REQ, sym:REQ
    IF flag
        PUBLIC sym
        sym:
    ENDIF
ENDM

; ---------------------------------------------------------------- DATA
.data
IF VIBRATO_OR_TREMOLO
sin127 db 00h,0Ch,19h,25h,31h,3Ch,47h,51h,5Ah,62h,6Ah,70h,75h,7Ah,7Dh,7Eh
       db 7Fh,7Eh,7Dh,7Ah,75h,70h,6Ah,62h,5Ah,51h,47h,3Ch,31h,25h,19h,0Ch
ENDIF
IF INSTRUMENTVIBRATO_ON
sin64  db 00h,02h,03h,05h,06h,08h,09h,0Bh,0Ch,0Eh,10h,11h,13h,14h,16h,17h
       db 18h,1Ah,1Bh,1Dh,1Eh,20h,21h,22h,24h,25h,26h,27h,29h,2Ah,2Bh,2Ch
       db 2Dh,2Eh,2Fh,30h,31h,32h,33h,34h,35h,36h,37h,38h,38h,39h,3Ah,3Bh
       db 3Bh,3Ch,3Ch,3Dh,3Dh,3Eh,3Eh,3Eh,3Fh,3Fh,3Fh,40h,40h,40h,40h,40h
ENDIF
IF AMIGAPERIODS_ON
f0_0833 dd 8.3333336e-2
f13_375 dd 1.3375e1
ENDIF
f0_0013 dd 1.302083375e-3
f8363_0 dd 8.3630004275e3

IF VOL_CONTROL_ON
vol_scale dw 1,130,164,207,260,328,413,519,654,823,1036,1305,1642,2068
          dw 2603,3277,4125,5193,6538,8231,10362,13045,16423,20675,26029,32768
ENDIF

IF DRIVER_WINMM
; WAVEFORMATEX: PCM, 2 ch, 48 kHz, 16 bit
pcm dw 1, 2
    dd FSOUND_MixRate, FSOUND_MixRate*4
    dw 4, 16, 0
ENDIF

.data?
ALIGN 16
_mod          db uF_MOD_alloc dup(?)
ALIGN 16
mmt           db 16 dup(?)
hHeap         dq ?
hThread       dq ?
hWaveOut      dq ?
hFile         dq ?
uFMOD_FillBlk dd ?
SW_Exit       dd ?
ALIGN 16
MixBuf        db FSOUND_BlockSize*8 dup(?)
ufmod_noloop  db ?
ufmod_pause_  db ?
ALIGN 4
mix_endflag   dw ?
mix_count     dd ?
mix_count_before dd ?
mix_ramp_left dd ?
mix_ramp_right dd ?
; memory/file/resource state
mmf_len       dd ?
mmf_pos       dd ?
ALIGN 8
mmf_ptr       dq ?
mmf_module    dq ?
mmf_cache     dd ?
; public callbacks (kept out of the mixer's scratch path)
ALIGN 8
uFMOD_fopen   dq ?
uFMOD_fread   dq ?
uFMOD_fclose  dq ?
ufmod_vol     dd ?
; DirectSound scratch
ALIGN 8
ds_ptr1       dq ?
ds_bytes1     dd ?
ds_playcursor dd ?
IF DRIVER_WINMM
          dd ?
databuf   dd FSOUND_BufferSize dup(?)
ALIGN 16
MixBlock  db uF_WMMBlock_size dup(?)
ENDIF
IF DRIVER_OPENAL
databuf   dd totalblocks dup(?)   ; ALuint buffer names
oal_bufid dd ?
oal_value dd ?
ENDIF
IF INFO_API_ON
RealBlock dd ?
time_ms   dd ?
tInfo     db uF_STATS_size*totalblocks dup(?)
szTtl     db 64 dup(?)
ENDIF
ALIGN 16
DummySamp db uF_SAMP_size dup(?)

.code
include core64.asm
include ufmod64.asm
END
