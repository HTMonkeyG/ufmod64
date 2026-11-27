; LINUX_DEFS64.INC
; ----------------
; uFMOD x64 Linux: syscall numbers and driver constants.

; Linux x86-64 syscall numbers.  Threads use pthread_create/pthread_join
; (the original 32-bit Linux uFMOD used clone(); pthreads give the mixer
; thread a proper TLS block, which OpenAL's current-context needs).
SYS_read      EQU 0
SYS_write     EQU 1
SYS_open      EQU 2
SYS_close     EQU 3
SYS_lseek     EQU 8
SYS_mmap      EQU 9
SYS_munmap    EQU 11
SYS_ioctl     EQU 16
SYS_nanosleep EQU 35

PROT_READ_WRITE EQU 3
MAP_PRIV_ANON   EQU 22h

O_RDONLY EQU 0
O_WRONLY EQU 1

; OSS ioctl requests
SNDCTL_DSP_SETFRAGMENT EQU 0C004500Ah
SNDCTL_DSP_SAMPLESIZE  EQU 0C0045005h
SNDCTL_DSP_STEREO      EQU 0C0045003h
SNDCTL_DSP_SPEED       EQU 0C0045002h
SNDCTL_DSP_GETOSPACE   EQU 800C500Ch

; ALSA constants
SND_PCM_STREAM_PLAYBACK      EQU 0
SND_PCM_ACCESS_RW_INTERLEAVED EQU 3
SND_PCM_FORMAT_S16_LE        EQU 2

; OpenAL constants
AL_FORMAT_STEREO16   EQU 1103h
AL_BUFFER            EQU 1009h
AL_SOURCE_STATE      EQU 1010h
AL_PLAYING           EQU 1012h
AL_BUFFERS_PROCESSED EQU 1016h
