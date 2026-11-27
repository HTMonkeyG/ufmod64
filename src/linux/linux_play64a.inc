; LINUX_PLAY64A.INC
; -----------------
; uFMOD x64 Linux: PlaySong (OSS / ALSA / OpenAL).

EXPORTcc DRIVER_OSS,    uFMOD_PlaySong
EXPORTcc DRIVER_ALSA,   uFMOD_ALSAPlaySong
EXPORTcc DRIVER_OPENAL, uFMOD_OALPlaySong

    push rbp
    mov  rbp, rsp
    push rbx
    push r12
    push r13
    push r14
    push r15
    sub  rsp, 40

    mov  rbx, rdi                  ; lpXM
    mov  r12, rsi                  ; param
    mov  r13d, edx                 ; fdwSong
IF DRIVER_ALSA
    mov  r14, rcx                  ; PCM device name
ENDIF
IF DRIVER_OPENAL
    mov  r14, rcx                  ; OpenAL source
ENDIF

    call uFMOD_FreeSong
    test rbx, rbx
    jz   play_fail

    ; reset state / select callbacks
    mov  dword ptr [mmf_pos], 0
    mov  dword ptr [mmf_cache], 0
    mov  qword ptr [mmf_ptr], 0
    test r13b, XM_MEMORY
    jz   play_not_memory
    mov  dword ptr [mmf_len], r12d
    mov  qword ptr [mmf_ptr], rbx
    lea  rax, [mem_open]
    mov  qword ptr [uFMOD_fopen], rax
    lea  rax, [mem_read]
    mov  qword ptr [uFMOD_fread], rax
    lea  rax, [mem_open]
    mov  qword ptr [uFMOD_fclose], rax
    jmp  play_callbacks_set
play_not_memory:
    test r13b, XM_FILE
    jz   play_fail
    mov  dword ptr [mmf_len], -1
    lea  rax, [file_open]
    mov  qword ptr [uFMOD_fopen], rax
    lea  rax, [file_read]
    mov  qword ptr [uFMOD_fread], rax
    lea  rax, [file_close]
    mov  qword ptr [uFMOD_fclose], rax
play_callbacks_set:

    ; flags
    xor  eax, eax
    test r13b, XM_NOLOOP
    setnz al
    mov  byte ptr [ufmod_noloop], al
    xor  eax, eax
    test r13b, XM_SUSPENDED
    setnz al
    mov  byte ptr [ufmod_pause_], al

    cmp  dword ptr [ufmod_vol], 0
    jne  play_vol_ok
    mov  dword ptr [ufmod_vol], 32768
play_vol_ok:

    ; *** OPEN THE OUTPUT DRIVER
IF DRIVER_OSS
    lea  rdi, [OSS_driver]
    mov  esi, O_WRONLY
    xor  edx, edx
    mov  eax, SYS_open
    syscall
    cmp  rax, -4096
    ja   play_fail
    mov  dword ptr [oss_fd], eax
ENDIF
IF DRIVER_ALSA
    lea  rdi, [hPCM]
    mov  rsi, r14
    test rsi, rsi
    jnz  alsa_dev_ok
    lea  rsi, [default_pcm]
alsa_dev_ok:
    xor  edx, edx                  ; SND_PCM_STREAM_PLAYBACK
    xor  ecx, ecx                  ; mode
    call snd_pcm_open
    test eax, eax
    js   play_fail
ENDIF
IF DRIVER_OPENAL
    test r14, r14
    jz   play_fail
    mov  dword ptr [oal_source], r14d
    call alcGetCurrentContext
    mov  qword ptr [oal_context], rax
    mov  edi, totalblocks
    lea  rsi, [databuf]
    call alGenBuffers
ENDIF

    ; *** LOAD THE SONG
    mov  rsi, rbx
    call LoadXM
    mov  r15d, eax
    call qword ptr [uFMOD_fclose]
    test r15d, r15d
    jz   play_fail

IF DRIVER_OSS
    ; *** INIT OSS
    mov  eax, totalblocks*10000h + FSOUND_Block + 2
    mov  dword ptr [ioctl_arg], eax
    mov  edi, dword ptr [oss_fd]
    mov  esi, SNDCTL_DSP_SETFRAGMENT
    lea  rdx, [ioctl_arg]
    mov  eax, SYS_ioctl
    syscall

    mov  dword ptr [ioctl_arg], 16
    mov  edi, dword ptr [oss_fd]
    mov  esi, SNDCTL_DSP_SAMPLESIZE
    lea  rdx, [ioctl_arg]
    mov  eax, SYS_ioctl
    syscall
    cmp  dword ptr [ioctl_arg], 16
    jne  play_fail

    mov  dword ptr [ioctl_arg], 1
    mov  edi, dword ptr [oss_fd]
    mov  esi, SNDCTL_DSP_STEREO
    lea  rdx, [ioctl_arg]
    mov  eax, SYS_ioctl
    syscall
    cmp  dword ptr [ioctl_arg], 1
    jne  play_fail

    mov  dword ptr [ioctl_arg], FSOUND_MixRate
    mov  edi, dword ptr [oss_fd]
    mov  esi, SNDCTL_DSP_SPEED
    lea  rdx, [ioctl_arg]
    mov  eax, SYS_ioctl
    syscall
    cmp  dword ptr [ioctl_arg], FSOUND_MixRate
    jne  play_fail

    mov  dword ptr [oss_bufinfo+12], 0
    mov  edi, dword ptr [oss_fd]
    mov  esi, SNDCTL_DSP_GETOSPACE
    lea  rdx, [oss_bufinfo]
    mov  eax, SYS_ioctl
    syscall
    test rax, rax
    js   oss_default
    mov  eax, dword ptr [oss_bufinfo+12]
    sar  eax, FSOUND_Block+2
    cmp  eax, 1
    jle  play_fail
    cmp  eax, totalblocks
    jle  oss_store
    mov  eax, totalblocks
oss_store:
    mov  dword ptr [oss_numblocks], eax
    jmp  oss_ready
oss_default:
    mov  dword ptr [oss_numblocks], totalblocks
oss_ready:
ENDIF

IF DRIVER_ALSA
    ; *** INIT ALSA (params live in MixBuf; it is cleared later)
    mov  rdi, qword ptr [hPCM]
    lea  rsi, [MixBuf]
    call snd_pcm_hw_params_any
    test eax, eax
    js   play_fail

    mov  rdi, qword ptr [hPCM]
    lea  rsi, [MixBuf]
    mov  edx, SND_PCM_ACCESS_RW_INTERLEAVED
    call snd_pcm_hw_params_set_access
    test eax, eax
    js   play_fail

    mov  rdi, qword ptr [hPCM]
    lea  rsi, [MixBuf]
    mov  edx, SND_PCM_FORMAT_S16_LE
    call snd_pcm_hw_params_set_format
    test eax, eax
    js   play_fail

    mov  dword ptr [alsa_dir], 0
    mov  rdi, qword ptr [hPCM]
    lea  rsi, [MixBuf]
    lea  rdx, [alsa_rate]
    lea  rcx, [alsa_dir]
    call snd_pcm_hw_params_set_rate_min
    test eax, eax
    js   play_fail

    mov  rdi, qword ptr [hPCM]
    lea  rsi, [MixBuf]
    mov  edx, 2
    call snd_pcm_hw_params_set_channels
    test eax, eax
    js   play_fail

    mov  dword ptr [alsa_dir], 0
    mov  dword ptr [alsa_periods], 2
    mov  rdi, qword ptr [hPCM]
    lea  rsi, [MixBuf]
    lea  rdx, [alsa_periods]
    lea  rcx, [alsa_dir]
    call snd_pcm_hw_params_set_periods_min

    mov  qword ptr [alsa_bufsize], FSOUND_BufferSize
    mov  rdi, qword ptr [hPCM]
    lea  rsi, [MixBuf]
    lea  rdx, [alsa_bufsize]
    call snd_pcm_hw_params_set_buffer_size_min

    mov  rdi, qword ptr [hPCM]
    lea  rsi, [MixBuf]
    call snd_pcm_hw_params
    test eax, eax
    js   play_fail
ENDIF

    ; *** PREFILL
    xor  r15d, r15d
play_prefill:
IF DRIVER_OPENAL
    mov  eax, dword ptr [uFMOD_FillBlk]
    lea  r10, [databuf]
    mov  eax, dword ptr [r10+rax*4]
    mov  dword ptr [oal_bufid], eax
    call alGetError
    test eax, eax
    jnz  play_fail
ENDIF
    call uFMOD_SW_Fill
    cmp  dword ptr [uFMOD_FillBlk], r15d
    jnz  play_prefill
    mov  dword ptr [SW_Exit], 0

    ; *** CREATE THE MIXER THREAD
    lea  rdi, [TID]
    xor  esi, esi
    lea  rdx, [uFMOD_Thread]
    xor  ecx, ecx
    call pthread_create
    test eax, eax
    jnz  play_fail
    mov  eax, 1
    jmp  play_exit

play_fail:
    call uFMOD_FreeSong
    xor  eax, eax
play_exit:
    add  rsp, 40
    pop  r15
    pop  r14
    pop  r13
    pop  r12
    pop  rbx
    pop  rbp
    ret
