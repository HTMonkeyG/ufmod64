; LINUX_PLAY64B.INC
; -----------------
; uFMOD x64 Linux: FreeSong and mixer thread.

; ------------------------------------------------------------ FREE SONG
uFMOD_FreeSong:
    push rbp
    mov  rbp, rsp
    push rbx
    push r12
    push r13
    push r14
    sub  rsp, 32

    mov  rdi, qword ptr [TID]
    test rdi, rdi
    jz   free_thread_done
    mov  dword ptr [SW_Exit], 1
    xor  esi, esi
    call pthread_join
free_thread_done:
    mov  qword ptr [TID], 0
    mov  dword ptr [uFMOD_FillBlk], 0

IF DRIVER_OSS
    mov  edi, dword ptr [oss_fd]
    test edi, edi
    jz   free_snd_closed
    mov  eax, SYS_close
    syscall
    mov  dword ptr [oss_fd], 0
ENDIF
IF DRIVER_ALSA
    mov  rdi, qword ptr [hPCM]
    test rdi, rdi
    jz   free_snd_closed
    call snd_pcm_drop
    mov  rdi, qword ptr [hPCM]
    call snd_pcm_close
    mov  qword ptr [hPCM], 0
ENDIF
IF DRIVER_OPENAL
    mov  edi, dword ptr [oal_source]
    test edi, edi
    jz   free_snd_closed
    call alSourceStop
    mov  edi, dword ptr [oal_source]
    mov  esi, AL_BUFFER
    xor  edx, edx
    call alSourcei
    mov  edi, totalblocks
    lea  rsi, [databuf]
    call alDeleteBuffers
    mov  dword ptr [oal_source], 0
ENDIF

free_snd_closed:
    ; free the mmap heap
    mov  rbx, qword ptr [ufmod_heap]
free_heap:
    test rbx, rbx
    jz   free_done
    mov  r12, qword ptr [rbx]
    mov  rsi, qword ptr [rbx+16]
    mov  rdi, rbx
    mov  eax, SYS_munmap
    syscall
    mov  rbx, r12
    jmp  free_heap
free_done:
    mov  qword ptr [ufmod_heap], 0

    ; clear info state
    lea  rdi, [RealBlock]
    mov  ecx, uF_STATS_size*totalblocks/4+4
    xor  eax, eax
    rep  stosd
    lea  rdi, [szTtl]
    mov  ecx, 64/4
    xor  eax, eax
    rep  stosd

    add  rsp, 32
    pop  r14
    pop  r13
    pop  r12
    pop  rbx
    pop  rbp
    xor  eax, eax
    ret

; --------------------------------------------------------------- THREAD
uFMOD_Thread:
    push rbp
    mov  rbp, rsp
    push rbx
    push r12
    push r13
    push r14
    sub  rsp, 32

IF DRIVER_OPENAL
    ; OpenAL's "current context" is thread-local; re-establish the
    ; context the caller had when PlaySong was invoked.
    mov  rdi, qword ptr [oal_context]
    test rdi, rdi
    jz   oal_ctx_done
    call alcMakeContextCurrent
oal_ctx_done:
ENDIF

thread_loop_1:
IF DRIVER_OPENAL
    mov  edi, dword ptr [oal_source]
    mov  esi, AL_SOURCE_STATE
    lea  rdx, [oal_value]
    call alGetSourcei
    cmp  dword ptr [oal_value], AL_PLAYING
    je   oal_playing
    mov  edi, dword ptr [oal_source]
    call alSourcePlay
oal_playing:
    mov  dword ptr [oal_value], 0
    mov  edi, dword ptr [oal_source]
    mov  esi, AL_BUFFERS_PROCESSED
    lea  rdx, [oal_value]
    call alGetSourcei
    mov  esi, dword ptr [oal_value]
ENDIF
IF DRIVER_ALSA
    mov  rdi, qword ptr [hPCM]
    call snd_pcm_avail_update
    test rax, rax
    js   alsa_prepare
    mov  esi, eax
    sar  esi, FSOUND_Block
    jmp  alsa_ready
alsa_prepare:
    mov  rdi, qword ptr [hPCM]
    call snd_pcm_prepare
alsa_ready:
ENDIF
IF DRIVER_OSS
    xor  esi, esi
ENDIF

thread_loop_2:
    mov  qword ptr [rsp], 0
    mov  qword ptr [rsp+8], 4000000
    mov  rdi, rsp
    mov  eax, SYS_nanosleep
    syscall
    cmp  dword ptr [SW_Exit], 0
    jne  thread_exit

IF DRIVER_OPENAL
    dec  esi
    js   thread_loop_1
    mov  edi, dword ptr [oal_source]
    mov  esi, 1
    lea  rdx, [oal_bufid]
    call alSourceUnqueueBuffers
ENDIF
IF DRIVER_ALSA
    ; writei() itself paces us; if avail reports 0 (e.g. the ALSA
    ; "null" plugin never advances), still try one block and let
    ; writei block until the device has room.
    dec  esi
    js   alsa_one_block
    jmp  alsa_fill_ok
alsa_one_block:
    mov  esi, 1
alsa_fill_ok:
ENDIF

IF INFO_API_ON
    cmp  byte ptr [ufmod_pause_], 0
    jne  thread_realblock_ok
    inc  byte ptr [RealBlock]
    IF DRIVER_OSS
    movzx eax, byte ptr [RealBlock]
    cmp  eax, dword ptr [oss_numblocks]
    ELSE
    cmp  byte ptr [RealBlock], totalblocks
    ENDIF
    jl   thread_realblock_ok
    mov  byte ptr [RealBlock], 0
thread_realblock_ok:
ENDIF

    call uFMOD_SW_Fill
    jmp  thread_loop_2

thread_exit:
    add  rsp, 32
    pop  r14
    pop  r13
    pop  r12
    pop  rbx
    pop  rbp
    xor  eax, eax
    ret
