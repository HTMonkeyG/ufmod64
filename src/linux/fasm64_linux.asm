; FASM64_LINUX.ASM
; -----------------
; uFMOD x64 Linux - FASM wrapper / configuration (ELF64, System V ABI).
;
; Build variants: include this file from a small source defining
;   UF_OUTPUT equ OSS | ALSA | OPENAL
; (see src/linux/build_*_linux.asm).  Default: ALSA.

format ELF64

; ---------------------------------------------------------------- CONFIG
if UF_OUTPUT eq OSS
    DRIVER_OSS    = 1
    DRIVER_ALSA   = 0
    DRIVER_OPENAL = 0
else
    if UF_OUTPUT eq ALSA
        DRIVER_OSS    = 0
        DRIVER_ALSA   = 1
        DRIVER_OPENAL = 0
    else
        if UF_OUTPUT eq OPENAL
            DRIVER_OSS    = 0
            DRIVER_ALSA   = 0
            DRIVER_OPENAL = 1
        else
            display 'UF_OUTPUT not specified (defaulting to ALSA)',13,10
            DRIVER_OSS    = 0
            DRIVER_ALSA   = 1
            DRIVER_OPENAL = 0
        end if
    end if
end if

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

include 'eff.inc'
include 'equs64.inc'

extrn pthread_create
extrn pthread_join

; --------------------------------------------------------------- IMPORTS
if DRIVER_ALSA
    extrn snd_pcm_open
    extrn snd_pcm_drop
    extrn snd_pcm_close
    extrn snd_pcm_writei
    extrn snd_pcm_prepare
    extrn snd_pcm_hw_params
    extrn snd_pcm_avail_update
    extrn snd_pcm_hw_params_any
    extrn snd_pcm_hw_params_set_access
    extrn snd_pcm_hw_params_set_format
    extrn snd_pcm_hw_params_set_channels
    extrn snd_pcm_hw_params_set_rate_min
    extrn snd_pcm_hw_params_set_periods_min
    extrn snd_pcm_hw_params_set_buffer_size_min
end if

if DRIVER_OPENAL
    extrn alcGetCurrentContext
    extrn alcMakeContextCurrent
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

; --------------------------------------------------------------- MACROS
macro EXPORTcc flag*, symbol* {
    if flag
        public symbol
        symbol:
    end if
}

; ------------------------------------------------------------------ DATA
section '.data' writeable align 16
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

OSS_driver  db "/dev/dsp",0
default_pcm db "default",0

; ------------------------------------------------------------------- BSS
section '.bss' writeable align 16
align 16
_mod            rb uF_MOD_alloc
align 16
ufmod_heap      rq 1
TID             rq 1
hFile           rq 1
hPCM            rq 1
oss_fd          rd 1
oal_source      rd 1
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
mmf_len         rd 1
mmf_pos         rd 1
align 8
mmf_ptr         rq 1
mmf_cache       rd 1
align 8
uFMOD_fopen     rq 1
uFMOD_fread     rq 1
uFMOD_fclose    rq 1
ufmod_vol       rd 1
databuf         rd totalblocks
oal_bufid       rd 1
oal_value       rd 1
align 8
oal_context     rq 1
oss_numblocks   rd 1
ioctl_arg       rd 1
oss_bufinfo     rb 16
alsa_rate       rd 1
alsa_dir        rd 1
alsa_periods    rd 1
align 8
alsa_bufsize    rq 1
RealBlock       rd 1
time_ms         rd 1
tInfo           rb uF_STATS_size*totalblocks
szTtl           rb 64
align 16
DummySamp       rb uF_SAMP_size

; ------------------------------------------------------------------ CODE
section '.text' executable align 16
include 'core64_fasm.inc'
include 'ufmod64_linux_fasm.inc'
