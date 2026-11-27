; NASM64_LINUX.ASM
; -----------------
; uFMOD x64 Linux - NASM wrapper / configuration (ELF64, System V ABI).
;
; Build variants (nasm -d...):
;   -DOSS    -> OSS driver,    exports uFMOD_PlaySong
;   -DALSA   -> ALSA driver,   exports uFMOD_ALSAPlaySong
;   -DOPENAL -> OpenAL driver, exports uFMOD_OALPlaySong
;   (default: ALSA)

bits 64
default rel

%assign DRIVER_OSS    0
%assign DRIVER_ALSA   0
%assign DRIVER_OPENAL 0
%ifdef OSS
    %assign DRIVER_OSS 1
%else
    %ifdef ALSA
        %assign DRIVER_ALSA 1
    %else
        %ifdef OPENAL
            %assign DRIVER_OPENAL 1
        %else
            %assign DRIVER_ALSA 1
        %endif
    %endif
%endif

FSOUND_MixRate equ 48000
FREQ_40HZ_p    equ 1B4E8h
FREQ_40HZ_f    equ 369D00h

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
FMT_DLL        equ 0

%include "eff.inc"
%include "equs64.inc"

extern pthread_create
extern pthread_join

%if DRIVER_ALSA
    extern snd_pcm_open
    extern snd_pcm_drop
    extern snd_pcm_close
    extern snd_pcm_writei
    extern snd_pcm_prepare
    extern snd_pcm_hw_params
    extern snd_pcm_avail_update
    extern snd_pcm_hw_params_any
    extern snd_pcm_hw_params_set_access
    extern snd_pcm_hw_params_set_format
    extern snd_pcm_hw_params_set_channels
    extern snd_pcm_hw_params_set_rate_min
    extern snd_pcm_hw_params_set_periods_min
    extern snd_pcm_hw_params_set_buffer_size_min
%endif

%if DRIVER_OPENAL
    extern alcGetCurrentContext
    extern alcMakeContextCurrent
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

%macro EXPORTcc 2
    %if %1
        global %2
        %2:
    %endif
%endmacro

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

OSS_driver  db "/dev/dsp",0
default_pcm db "default",0

section .bss
alignb 16
_mod            resb uF_MOD_alloc
alignb 16
ufmod_heap      resq 1
TID             resq 1
hFile           resq 1
hPCM            resq 1
oss_fd          resd 1
oal_source      resd 1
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
mmf_len         resd 1
mmf_pos         resd 1
alignb 8
mmf_ptr         resq 1
mmf_cache       resd 1
alignb 8
uFMOD_fopen     resq 1
uFMOD_fread     resq 1
uFMOD_fclose    resq 1
ufmod_vol       resd 1
databuf         resd totalblocks
oal_bufid       resd 1
oal_value       resd 1
alignb 8
oal_context     resq 1
oss_numblocks   resd 1
ioctl_arg       resd 1
oss_bufinfo     resb 16
alsa_rate       resd 1
alsa_dir        resd 1
alsa_periods    resd 1
alignb 8
alsa_bufsize    resq 1
RealBlock       resd 1
time_ms         resd 1
tInfo           resb uF_STATS_size*totalblocks
szTtl           resb 64
alignb 16
DummySamp       resb uF_SAMP_size

section .text
%include "core64_nasm.inc"
%include "ufmod64_linux_nasm.inc"
