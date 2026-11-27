; NASM64.ASM
; ----------
; uFMOD x64 port - NASM (win64 COFF) wrapper / configuration.
;
; Build variants (nasm -d...):
;   -DWINMM       -> WINMM driver, exports uFMOD_*
;   -DDIRECTSOUND -> DirectSound driver, exports uFMOD_DS*
;   -DOPENAL      -> OpenAL driver, exports uFMOD_OAL*
;
; The common sources are translated from the MASM originals by
; tools/masm2nasm.py (IF/ENDIF -> %if/%endif, PUBLIC -> global, PTR
; removed).  The generated files are checked in so NASM builds do not
; require Python; run tools/masm2nasm.py after editing the MASM sources.

bits 64
default rel

; ---------------------------------------------------------------- CONFIG
%assign DRIVER_WINMM       0
%assign DRIVER_DIRECTSOUND 0
%assign DRIVER_OPENAL      0
%ifdef WINMM
    %assign DRIVER_WINMM 1
%else
    %ifdef DIRECTSOUND
        %assign DRIVER_DIRECTSOUND 1
    %else
        %ifdef OPENAL
            %assign DRIVER_OPENAL 1
        %else
            %assign DRIVER_WINMM 1
        %endif
    %endif
%endif

FSOUND_MixRate equ 48000
FREQ_40HZ_p    equ 1B4E8h
FREQ_40HZ_f    equ 369D00h

%if DRIVER_WINMM
uF_WMMBlock_lpData          equ 0
uF_WMMBlock_dwBufferLength  equ 8
uF_WMMBlock_dwBytesRecorded equ 12
uF_WMMBlock_dwUser          equ 16
uF_WMMBlock_dwFlags         equ 24
uF_WMMBlock_dwLoops         equ 28
uF_WMMBlock_lpNext          equ 32
uF_WMMBlock_Reserved        equ 40
uF_WMMBlock_size            equ 48
%endif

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

%include "eff.inc"
%include "equs64.inc"

; --------------------------------------------------------------- IMPORTS
extern HeapAlloc
extern HeapCreate
extern HeapDestroy
extern CreateThread
extern SetThreadPriority
extern WaitForSingleObject
extern CloseHandle
extern Sleep
extern GetModuleHandleA

%if DRIVER_WINMM
    extern waveOutOpen
    extern waveOutClose
    extern waveOutPrepareHeader
    extern waveOutUnprepareHeader
    extern waveOutWrite
    extern waveOutReset
    extern waveOutGetPosition
%endif

%if DRIVER_OPENAL
    extern alBufferData
    extern alDeleteBuffers
    extern alGenBuffers
    extern alGetError
    extern alGetSourcei
    extern alSourcei
    extern alSourcePlay
    extern alSourceQueueBuffers
    extern alSourceStop
    extern alSourceUnqueueBuffers
%endif

%if XM_FILE_ON
    %if UCODE
        extern CreateFileW
    %else
        extern CreateFileA
    %endif
    extern ReadFile
    extern SetFilePointer
%endif

%if XM_RC_ON
    extern FindResourceA
    extern LoadResource
    extern SizeofResource
%endif

; --------------------------------------------------------------- MACROS
%macro EXPORTcc 2
    %if %1
        global %2
        %2:
    %endif
%endmacro

; ------------------------------------------------------------------ DATA
section .data
%if VIBRATO_OR_TREMOLO
sin127 db 00h,0Ch,19h,25h,31h,3Ch,47h,51h,5Ah,62h,6Ah,70h,75h,7Ah,7Dh,7Eh
       db 7Fh,7Eh,7Dh,7Ah,75h,70h,6Ah,62h,5Ah,51h,47h,3Ch,31h,25h,19h,0Ch
%endif
%if INSTRUMENTVIBRATO_ON
sin64  db 00h,02h,03h,05h,06h,08h,09h,0Bh,0Ch,0Eh,10h,11h,13h,14h,16h,17h
       db 18h,1Ah,1Bh,1Dh,1Eh,20h,21h,22h,24h,25h,26h,27h,29h,2Ah,2Bh,2Ch
       db 2Dh,2Eh,2Fh,30h,31h,32h,33h,34h,35h,36h,37h,38h,38h,39h,3Ah,3Bh
       db 3Bh,3Ch,3Ch,3Dh,3Dh,3Eh,3Eh,3Eh,3Fh,3Fh,3Fh,40h,40h,40h,40h,40h
%endif
%if AMIGAPERIODS_ON
f0_0833 dd 8.3333336e-2
f13_375 dd 1.3375e1
%endif
f0_0013 dd 1.302083375e-3
f8363_0 dd 8.3630004275e3

%if VOL_CONTROL_ON
vol_scale dw 1,130,164,207,260,328,413,519,654,823,1036,1305,1642,2068
          dw 2603,3277,4125,5193,6538,8231,10362,13045,16423,20675,26029,32768
%endif

%if DRIVER_WINMM
; WAVEFORMATEX: PCM, 2 ch, 48 kHz, 16 bit
pcm dw 1, 2
    dd FSOUND_MixRate, FSOUND_MixRate*4
    dw 4, 16, 0
%endif

; ------------------------------------------------------------------- BSS
section .bss
alignb 16
_mod            resb uF_MOD_alloc
alignb 16
mmt             resb 16
hHeap           resq 1
hThread         resq 1
hWaveOut        resq 1
hFile           resq 1
uFMOD_FillBlk   resd 1
SW_Exit         resd 1
alignb 16
MixBuf          resb FSOUND_BlockSize*8
ufmod_noloop    resb 1
ufmod_pause_    resb 1
alignb 4
mix_endflag     resw 1
mix_count       resd 1
mix_count_before resd 1
mix_ramp_left   resd 1
mix_ramp_right  resd 1
; memory/file/resource state
mmf_len         resd 1
mmf_pos         resd 1
alignb 8
mmf_ptr         resq 1
mmf_module      resq 1
mmf_cache       resd 1
; public callbacks
alignb 8
uFMOD_fopen     resq 1
uFMOD_fread     resq 1
uFMOD_fclose    resq 1
ufmod_vol       resd 1
; DirectSound scratch
alignb 8
ds_ptr1         resq 1
ds_bytes1       resd 1
ds_playcursor   resd 1
%if DRIVER_WINMM
databuf         resd FSOUND_BufferSize
alignb 16
MixBlock        resb uF_WMMBlock_size
%endif
%if DRIVER_OPENAL
databuf         resd totalblocks
oal_bufid       resd 1
oal_value       resd 1
%endif
%if INFO_API_ON
RealBlock       resd 1
time_ms         resd 1
tInfo           resb uF_STATS_size*totalblocks
szTtl           resb 64
%endif
alignb 16
DummySamp       resb uF_SAMP_size

; ------------------------------------------------------------------ CODE
section .text
%include "core64_nasm.inc"
%include "ufmod64_nasm.inc"
