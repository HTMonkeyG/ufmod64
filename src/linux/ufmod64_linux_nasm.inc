; ------------------------------------------------------------------
; Generated from src/linux/linux_defs64.inc by tools/masm2nasm.py (nasm) -- do not edit.
; ------------------------------------------------------------------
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

; ------------------------------------------------------------------
; Generated from src/linux/linux_alloc64.inc by tools/masm2nasm.py (nasm) -- do not edit.
; ------------------------------------------------------------------
; LINUX_ALLOC64.INC
; -----------------
; uFMOD x64 Linux: mmap-backed allocator, memory/file callbacks, lseek.

; ---------------------------------------------------------------- ALLOC
; EAX = bytes -> RAX = pointer or 0.  Blocks are 16-byte aligned.
; Header (32 bytes): +0 next, +8 free bytes, +16 total mmap size.
alloc:
    push rbx
    push r12
    push rsi
    push rdi
    add  eax, 15
    and  eax, -16
    jle  alloc_fail
    mov  r12d, eax; requested size
    mov  rbx, qword [ufmod_heap]
alloc_search:
    test rbx, rbx
    jz   alloc_new
    mov  rcx, qword [rbx+8]; free bytes
    cmp  rcx, r12
    jae  alloc_carve
    mov  rbx, qword [rbx]
    jmp  alloc_search
alloc_carve:
    sub  rcx, r12
    mov  qword [rbx+8], rcx
    lea  rax, [rbx+32]
    add  rax, rcx; allocate from the end of the free area
    jmp  alloc_done
alloc_new:
    mov  rsi, r12
    add  rsi, 32
    add  rsi, 4095
    and  rsi, -4096; total, page rounded
    xor  edi, edi
    mov  rdx, PROT_READ_WRITE
    mov  r10d, MAP_PRIV_ANON
    mov  r8, -1
    xor  r9d, r9d
    mov  eax, SYS_mmap
    syscall
    cmp  rax, -4096
    ja   alloc_fail
    mov  rcx, qword [ufmod_heap]
    mov  qword [rax], rcx; next
    mov  rdx, rsi
    sub  rdx, 32
    sub  rdx, r12; free
    mov  qword [rax+8], rdx
    mov  qword [rax+16], rsi; total
    mov  qword [ufmod_heap], rax
    add  rax, 32
    jmp  alloc_done
alloc_fail:
    xor  eax, eax
alloc_done:
    pop  rdi
    pop  rsi
    pop  r12
    pop  rbx
    ret

; ------------------------------------------------------- MEMORY CALLBACKS
mem_open:
    ret

; RAX = buffer, EDX = size
mem_read:
    push rdi
    mov  rdi, rax
    mov  eax, dword  [mmf_len]
    mov  ecx, edx
    add  edx, dword  [mmf_pos]
    cmp  edx, eax
    jl   mem_copy
    sub  eax, dword  [mmf_pos]
    xchg eax, ecx
mem_copy:
    test ecx, ecx
    jle  mem_read_R
    mov  eax, dword  [mmf_pos]
    add  rax, qword  [mmf_ptr]
    mov  dword  [mmf_pos], edx
mem_do_copy:
    mov  dl, byte  [rax]
    mov  byte  [rdi], dl
    inc  rax
    inc  rdi
    dec  ecx
    jnz  mem_do_copy
mem_read_R:
    pop  rdi
    ret

; --------------------------------------------------------- FILE CALLBACKS
; RSI = filename
file_open:
    push rbx
    push rsi
    push rdi
    mov  rbx, rsi
    mov  rdi, rbx
    xor  esi, esi; O_RDONLY
    xor  edx, edx; mode
    mov  eax, SYS_open
    syscall
    cmp  rax, -4096
    jbe  file_open_ok
    xor  eax, eax; mark failure
file_open_ok:
    mov  qword  [hFile], rax
    mov  dword  [mmf_len], -1
    mov  dword  [mmf_pos], 0
    mov  dword  [mmf_cache], 1; force the first read to fill the cache
    pop  rdi
    pop  rsi
    pop  rbx
    ret

; ECX = file offset, RDI = buffer, RSI = byte count
do_fread:
    push rbx
    push r12
    push rdi
    push rsi
    mov  rbx, rdi
    mov  r12, rsi
    mov  rdi, qword  [hFile]
    mov  esi, ecx; offset
    xor  edx, edx; SEEK_SET
    mov  eax, SYS_lseek
    syscall
    mov  rdi, qword  [hFile]
    mov  rsi, rbx
    mov  rdx, r12
    mov  eax, SYS_read
    syscall
    pop  rsi
    pop  rdi
    pop  r12
    pop  rbx
    ret

; RAX = buffer, EDX = size
file_read:
    push rbx
    push rbp
    push rsi
    push rdi
    mov  rdi, rax
    sub  rsp, 8; align for do_fread
    cmp  qword  [hFile], 0
    je   file_read_done
file_read_begin:
    test edx, edx
    jg   file_read_chk_cache
file_read_done:
    add  rsp, 8
    pop  rdi
    pop  rsi
    pop  rbp
    pop  rbx
    ret
file_read_chk_cache:
    mov  eax, dword  [mmf_pos]
    sub  eax, dword  [mmf_cache]
    js   file_read_cache_done
    mov  ecx, FSOUND_BlockSize*8
    sub  ecx, eax
    jle  file_read_cache_done
    lea  rsi, [MixBuf]
    add  rsi, rax
    sub  edx, ecx
    jns  file_read_do_cache
    add  ecx, edx
file_read_do_cache:
    add  dword  [mmf_pos], ecx
    rep  movsb
    test edx, edx
    jle  file_read_done
file_read_cache_done:
    ; FS batch read
    mov  ecx, edx
    add  ecx, dword  [mmf_pos]
    and  ecx, 0FFFFE000h
    sub  ecx, dword  [mmf_pos]
    jle  file_read_fs_done
    sub  edx, ecx
    mov  esi, ecx
    push rdx
    mov  eax, dword  [mmf_pos]
    add  dword  [mmf_pos], ecx
    mov  ecx, eax
    call do_fread
    add  rdi, rsi
    pop  rdx
file_read_fs_done:
    mov  ecx, dword  [mmf_pos]
    push rdi
    and  ecx, 0FFFFE000h
    push rdx
    mov  dword  [mmf_cache], ecx
    mov  esi, FSOUND_BlockSize*8
    lea  rdi, [MixBuf]
    call do_fread
    pop  rdx
    pop  rdi
    jmp  file_read_begin

file_close:
    push rdi
    mov  rdi, qword  [hFile]
    test rdi, rdi
    jz   file_close_R
    mov  eax, SYS_close
    syscall
    mov  qword  [hFile], 0
file_close_R:
    pop  rdi
    ret

; --------------------------------------------------------------- LSEEK
; EAX = pos, ECX = org, ZF = (org == 0)
uFMOD_lseek:
    lea  rdx, [mmf_pos]
    jz   lseek_mem_ok
    add  eax, dword  [rdx]
lseek_mem_ok:
    test eax, eax
    js   lseek_R
    cmp  eax, dword  [mmf_len]
    ja   lseek_R
    mov  dword  [rdx], eax
lseek_R:
    ret

; ------------------------------------------------------------------
; Generated from src/linux/linux_play64a.inc by tools/masm2nasm.py (nasm) -- do not edit.
; ------------------------------------------------------------------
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

    mov  rbx, rdi; lpXM
    mov  r12, rsi; param
    mov  r13d, edx; fdwSong
%if DRIVER_ALSA
    mov  r14, rcx; PCM device name
%endif
%if DRIVER_OPENAL
    mov  r14, rcx; OpenAL source
%endif

    call uFMOD_FreeSong
    test rbx, rbx
    jz   play_fail

    ; reset state / select callbacks
    mov  dword  [mmf_pos], 0
    mov  dword  [mmf_cache], 0
    mov  qword  [mmf_ptr], 0
    test r13b, XM_MEMORY
    jz   play_not_memory
    mov  dword  [mmf_len], r12d
    mov  qword  [mmf_ptr], rbx
    lea  rax, [mem_open]
    mov  qword  [uFMOD_fopen], rax
    lea  rax, [mem_read]
    mov  qword  [uFMOD_fread], rax
    lea  rax, [mem_open]
    mov  qword  [uFMOD_fclose], rax
    jmp  play_callbacks_set
play_not_memory:
    test r13b, XM_FILE
    jz   play_fail
    mov  dword  [mmf_len], -1
    lea  rax, [file_open]
    mov  qword  [uFMOD_fopen], rax
    lea  rax, [file_read]
    mov  qword  [uFMOD_fread], rax
    lea  rax, [file_close]
    mov  qword  [uFMOD_fclose], rax
play_callbacks_set:

    ; flags
    xor  eax, eax
    test r13b, XM_NOLOOP
    setnz al
    mov  byte  [ufmod_noloop], al
    xor  eax, eax
    test r13b, XM_SUSPENDED
    setnz al
    mov  byte  [ufmod_pause_], al

    cmp  dword  [ufmod_vol], 0
    jne  play_vol_ok
    mov  dword  [ufmod_vol], 32768
play_vol_ok:

    ; *** OPEN THE OUTPUT DRIVER
%if DRIVER_OSS
    lea  rdi, [OSS_driver]
    mov  esi, O_WRONLY
    xor  edx, edx
    mov  eax, SYS_open
    syscall
    cmp  rax, -4096
    ja   play_fail
    mov  dword  [oss_fd], eax
%endif
%if DRIVER_ALSA
    lea  rdi, [hPCM]
    mov  rsi, r14
    test rsi, rsi
    jnz  alsa_dev_ok
    lea  rsi, [default_pcm]
alsa_dev_ok:
    xor  edx, edx; SND_PCM_STREAM_PLAYBACK
    xor  ecx, ecx; mode
    call snd_pcm_open
    test eax, eax
    js   play_fail
%endif
%if DRIVER_OPENAL
    test r14, r14
    jz   play_fail
    mov  dword  [oal_source], r14d
    call alcGetCurrentContext
    mov  qword  [oal_context], rax
    mov  edi, totalblocks
    lea  rsi, [databuf]
    call alGenBuffers
%endif

    ; *** LOAD THE SONG
    mov  rsi, rbx
    call LoadXM
    mov  r15d, eax
    call qword  [uFMOD_fclose]
    test r15d, r15d
    jz   play_fail

%if DRIVER_OSS
    ; *** INIT OSS
    mov  eax, totalblocks*10000h + FSOUND_Block + 2
    mov  dword  [ioctl_arg], eax
    mov  edi, dword  [oss_fd]
    mov  esi, SNDCTL_DSP_SETFRAGMENT
    lea  rdx, [ioctl_arg]
    mov  eax, SYS_ioctl
    syscall

    mov  dword  [ioctl_arg], 16
    mov  edi, dword  [oss_fd]
    mov  esi, SNDCTL_DSP_SAMPLESIZE
    lea  rdx, [ioctl_arg]
    mov  eax, SYS_ioctl
    syscall
    cmp  dword  [ioctl_arg], 16
    jne  play_fail

    mov  dword  [ioctl_arg], 1
    mov  edi, dword  [oss_fd]
    mov  esi, SNDCTL_DSP_STEREO
    lea  rdx, [ioctl_arg]
    mov  eax, SYS_ioctl
    syscall
    cmp  dword  [ioctl_arg], 1
    jne  play_fail

    mov  dword  [ioctl_arg], FSOUND_MixRate
    mov  edi, dword  [oss_fd]
    mov  esi, SNDCTL_DSP_SPEED
    lea  rdx, [ioctl_arg]
    mov  eax, SYS_ioctl
    syscall
    cmp  dword  [ioctl_arg], FSOUND_MixRate
    jne  play_fail

    mov  dword  [oss_bufinfo+12], 0
    mov  edi, dword  [oss_fd]
    mov  esi, SNDCTL_DSP_GETOSPACE
    lea  rdx, [oss_bufinfo]
    mov  eax, SYS_ioctl
    syscall
    test rax, rax
    js   oss_default
    mov  eax, dword  [oss_bufinfo+12]
    sar  eax, FSOUND_Block+2
    cmp  eax, 1
    jle  play_fail
    cmp  eax, totalblocks
    jle  oss_store
    mov  eax, totalblocks
oss_store:
    mov  dword  [oss_numblocks], eax
    jmp  oss_ready
oss_default:
    mov  dword  [oss_numblocks], totalblocks
oss_ready:
%endif

%if DRIVER_ALSA
    ; *** INIT ALSA (params live in MixBuf; it is cleared later)
    mov  rdi, qword  [hPCM]
    lea  rsi, [MixBuf]
    call snd_pcm_hw_params_any
    test eax, eax
    js   play_fail

    mov  rdi, qword  [hPCM]
    lea  rsi, [MixBuf]
    mov  edx, SND_PCM_ACCESS_RW_INTERLEAVED
    call snd_pcm_hw_params_set_access
    test eax, eax
    js   play_fail

    mov  rdi, qword  [hPCM]
    lea  rsi, [MixBuf]
    mov  edx, SND_PCM_FORMAT_S16_LE
    call snd_pcm_hw_params_set_format
    test eax, eax
    js   play_fail

    mov  dword  [alsa_dir], 0
    mov  rdi, qword  [hPCM]
    lea  rsi, [MixBuf]
    lea  rdx, [alsa_rate]
    lea  rcx, [alsa_dir]
    call snd_pcm_hw_params_set_rate_min
    test eax, eax
    js   play_fail

    mov  rdi, qword  [hPCM]
    lea  rsi, [MixBuf]
    mov  edx, 2
    call snd_pcm_hw_params_set_channels
    test eax, eax
    js   play_fail

    mov  dword  [alsa_dir], 0
    mov  dword  [alsa_periods], 2
    mov  rdi, qword  [hPCM]
    lea  rsi, [MixBuf]
    lea  rdx, [alsa_periods]
    lea  rcx, [alsa_dir]
    call snd_pcm_hw_params_set_periods_min

    mov  qword  [alsa_bufsize], FSOUND_BufferSize
    mov  rdi, qword  [hPCM]
    lea  rsi, [MixBuf]
    lea  rdx, [alsa_bufsize]
    call snd_pcm_hw_params_set_buffer_size_min

    mov  rdi, qword  [hPCM]
    lea  rsi, [MixBuf]
    call snd_pcm_hw_params
    test eax, eax
    js   play_fail
%endif

    ; *** PREFILL
    xor  r15d, r15d
play_prefill:
%if DRIVER_OPENAL
    mov  eax, dword  [uFMOD_FillBlk]
    lea  r10, [databuf]
    mov  eax, dword  [r10+rax*4]
    mov  dword  [oal_bufid], eax
    call alGetError
    test eax, eax
    jnz  play_fail
%endif
    call uFMOD_SW_Fill
    cmp  dword  [uFMOD_FillBlk], r15d
    jnz  play_prefill
    mov  dword  [SW_Exit], 0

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

; ------------------------------------------------------------------
; Generated from src/linux/linux_play64b.inc by tools/masm2nasm.py (nasm) -- do not edit.
; ------------------------------------------------------------------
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

    mov  rdi, qword  [TID]
    test rdi, rdi
    jz   free_thread_done
    mov  dword  [SW_Exit], 1
    xor  esi, esi
    call pthread_join
free_thread_done:
    mov  qword  [TID], 0
    mov  dword  [uFMOD_FillBlk], 0

%if DRIVER_OSS
    mov  edi, dword  [oss_fd]
    test edi, edi
    jz   free_snd_closed
    mov  eax, SYS_close
    syscall
    mov  dword  [oss_fd], 0
%endif
%if DRIVER_ALSA
    mov  rdi, qword  [hPCM]
    test rdi, rdi
    jz   free_snd_closed
    call snd_pcm_drop
    mov  rdi, qword  [hPCM]
    call snd_pcm_close
    mov  qword  [hPCM], 0
%endif
%if DRIVER_OPENAL
    mov  edi, dword  [oal_source]
    test edi, edi
    jz   free_snd_closed
    call alSourceStop
    mov  edi, dword  [oal_source]
    mov  esi, AL_BUFFER
    xor  edx, edx
    call alSourcei
    mov  edi, totalblocks
    lea  rsi, [databuf]
    call alDeleteBuffers
    mov  dword  [oal_source], 0
%endif

free_snd_closed:
    ; free the mmap heap
    mov  rbx, qword  [ufmod_heap]
free_heap:
    test rbx, rbx
    jz   free_done
    mov  r12, qword  [rbx]
    mov  rsi, qword  [rbx+16]
    mov  rdi, rbx
    mov  eax, SYS_munmap
    syscall
    mov  rbx, r12
    jmp  free_heap
free_done:
    mov  qword  [ufmod_heap], 0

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

%if DRIVER_OPENAL
    ; OpenAL's "current context" is thread-local; re-establish the
    ; context the caller had when PlaySong was invoked.
    mov  rdi, qword  [oal_context]
    test rdi, rdi
    jz   oal_ctx_done
    call alcMakeContextCurrent
oal_ctx_done:
%endif

thread_loop_1:
%if DRIVER_OPENAL
    mov  edi, dword  [oal_source]
    mov  esi, AL_SOURCE_STATE
    lea  rdx, [oal_value]
    call alGetSourcei
    cmp  dword  [oal_value], AL_PLAYING
    je   oal_playing
    mov  edi, dword  [oal_source]
    call alSourcePlay
oal_playing:
    mov  dword  [oal_value], 0
    mov  edi, dword  [oal_source]
    mov  esi, AL_BUFFERS_PROCESSED
    lea  rdx, [oal_value]
    call alGetSourcei
    mov  esi, dword  [oal_value]
%endif
%if DRIVER_ALSA
    mov  rdi, qword  [hPCM]
    call snd_pcm_avail_update
    test rax, rax
    js   alsa_prepare
    mov  esi, eax
    sar  esi, FSOUND_Block
    jmp  alsa_ready
alsa_prepare:
    mov  rdi, qword  [hPCM]
    call snd_pcm_prepare
alsa_ready:
%endif
%if DRIVER_OSS
    xor  esi, esi
%endif

thread_loop_2:
    mov  qword  [rsp], 0
    mov  qword  [rsp+8], 4000000
    mov  rdi, rsp
    mov  eax, SYS_nanosleep
    syscall
    cmp  dword  [SW_Exit], 0
    jne  thread_exit

%if DRIVER_OPENAL
    dec  esi
    js   thread_loop_1
    mov  edi, dword  [oal_source]
    mov  esi, 1
    lea  rdx, [oal_bufid]
    call alSourceUnqueueBuffers
%endif
%if DRIVER_ALSA
    ; writei() itself paces us; if avail reports 0 (e.g. the ALSA
    ; "null" plugin never advances), still try one block and let
    ; writei block until the device has room.
    dec  esi
    js   alsa_one_block
    jmp  alsa_fill_ok
alsa_one_block:
    mov  esi, 1
alsa_fill_ok:
%endif

%if INFO_API_ON
    cmp  byte  [ufmod_pause_], 0
    jne  thread_realblock_ok
    inc  byte  [RealBlock]
    %if DRIVER_OSS
    movzx eax, byte  [RealBlock]
    cmp  eax, dword  [oss_numblocks]
    %else
    cmp  byte  [RealBlock], totalblocks
    %endif
    jl   thread_realblock_ok
    mov  byte  [RealBlock], 0
thread_realblock_ok:
%endif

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

; ------------------------------------------------------------------
; Generated from src/linux/linux_fill64.inc by tools/masm2nasm.py (nasm) -- do not edit.
; ------------------------------------------------------------------
; LINUX_FILL64.INC
; ----------------
; uFMOD x64 Linux: SW_Fill (clip mixer output and hand it to the driver).

uFMOD_SW_Fill:
    push rbp
    push rbx
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15
    sub  rsp, 72

    mov  ecx, FSOUND_BlockSize*2
    lea  rdi, [MixBuf]
    xor  eax, eax
    rep  stosd
    lea  r15, [MixBuf]
    mov  r14, r15
    lea  rsi, [_mod+36]

%if PAUSE_RESUME_ON
    cmp  byte  [ufmod_pause_], al
    mov  ebp, eax
    jne  do_swfill
%endif
    mov  ebp, FSOUND_BlockSize
    mov  ebx, dword  [rsi + uF_MOD_mixer_samplesleft-36]

fill_loop_1:
    test ebx, ebx
    jnz  mixedleft_nz
    cmp  dword  [rsi + uF_MOD_tick-36], ebx
    mov  rcx, qword  [rsi + uF_MOD_pattern-36]
    jne  update_effects
    dec  ebx
    mov  edx, dword  [rsi + uF_MOD_nextorder-36]
    mov  eax, dword  [rsi + uF_MOD_nextrow-36]
    mov  dword  [rsi + uF_MOD_nextorder-36], ebx
    test edx, edx
    mov  dword  [rsi + uF_MOD_nextrow-36], ebx
    jl   fill_nextrow
    mov  dword  [rsi + uF_MOD_order-36], edx
fill_nextrow:
    test eax, eax
    jl   update_note
    mov  dword  [rsi + uF_MOD_row-36], eax
update_note:
    call DoNote
    cmp  dword  [rsi + uF_MOD_nextrow-36], -1
    jne  inc_tick
    mov  eax, dword  [rsi + uF_MOD_row-36]
    inc  eax
    cmp  ax, word  [rbx]
    jl   set_nextrow
    mov  edx, dword  [rsi + uF_MOD_order-36]
    movzx ecx, word  [rsi + uF_MOD_numorders-36]
    inc  edx
    xor  eax, eax
    cmp  edx, ecx
    jl   set_nextorder
    cmp  byte  [ufmod_noloop], al
    je   set_restart
    mov  dword  [SW_Exit], 1
    jmp  inc_tick
set_restart:
    movzx edx, word  [rsi + uF_MOD_restart-36]
    cmp  edx, ecx
    sbb  ecx, ecx
    and  edx, ecx
set_nextorder:
    mov  dword  [rsi + uF_MOD_nextorder-36], edx
set_nextrow:
    mov  dword  [rsi + uF_MOD_nextrow-36], eax
    jmp  inc_tick
update_effects:
    call DoEffs
inc_tick:
    mov  eax, dword  [rsi + uF_MOD_speed-36]
    mov  ebx, dword  [rsi + uF_MOD_mixer_samplespertick-36]
    inc  dword  [rsi + uF_MOD_tick-36]
%if PATTERNDELAY_ON
    add  eax, dword  [rsi + uF_MOD_patterndelay-36]
%endif
    cmp  dword  [rsi + uF_MOD_tick-36], eax
    jl   mixedleft_nz
%if PATTERNDELAY_ON
    and  dword  [rsi + uF_MOD_patterndelay-36], 0
%endif
    and  dword  [rsi + uF_MOD_tick-36], 0
mixedleft_nz:
    mov  edi, ebp
    cmp  ebx, edi
    jae  fill_ramp
    mov  edi, ebx
fill_ramp:
    sub  ebp, edi
    lea  r8, [r14 + rdi*8]
    mov  rdx, r14
    call Ramp
    lea  r14, [r14 + rdi*8]
%if INFO_API_ON
    lea  eax, [rdi+rdi*4]
    cdq
    shl  eax, 2
    mov  ecx, FSOUND_MixRate/50
    div  ecx
    add  dword  [time_ms], eax
%endif
    sub  ebx, edi
    test ebp, ebp
    jnz  fill_loop_1
    mov  dword  [rsi + uF_MOD_mixer_samplesleft-36], ebx
%if INFO_API_ON
    mov  eax, dword  [uFMOD_FillBlk]
    lea  r10, [tInfo]
    lea  rdx, [r10 + rax*8 + 4]
    mov  ecx, dword  [rsi + uF_MOD_row-36]
    or   ecx, dword  [rsi + uF_MOD_order-2-36]
    mov  dword  [rdx], ecx
%endif

do_swfill:
    mov  rsi, r15
    xor  ebx, ebx
    xor  ebp, ebp
    mov  rdi, r15
    mov  ecx, FSOUND_BlockSize*2

fill_loop_2:
    lodsd
%if INFO_API_ON
    push rdi
    cdq
    mov  edi, eax
    push rsi
    xor  eax, edx
    mov  esi, 255*volumerampsteps/2
    sub  eax, edx
    xor  edx, edx
    div  esi
    cmp  edx, 255*volumerampsteps/4
    pop  rsi
    sbb  eax, -1
    cmp  eax, 8000h
    sbb  edx, edx
    not  edx
    or   eax, edx
    sar  edi, 31
    and  eax, 7FFFh
%if VOL_CONTROL_ON
    mul  dword  [ufmod_vol]
    shr  eax, 15
%endif
    ror  ecx, 1
    sbb  edx, edx
    and  edx, eax
    add  ebp, edx
    rol  ecx, 1
    sbb  edx, edx
    not  edx
    and  edx, eax
    add  ebx, edx
    xor  eax, edi
    sub  eax, edi
    pop  rdi
%else
    mov  ebx, eax
    cdq
    xor  eax, edx
    sub  eax, edx
    mov  ebp, 255*volumerampsteps/2
    xor  edx, edx
    div  ebp
    cmp  edx, 255*volumerampsteps/4
    sbb  eax, -1
    cmp  eax, 8000h
    sbb  edx, edx
    not  edx
    or   eax, edx
    sar  ebx, 31
    and  eax, 7FFFh
%if VOL_CONTROL_ON
    mul  dword  [ufmod_vol]
    shr  eax, 15
%endif
    xor  eax, ebx
    sub  eax, ebx
%endif
    dec  ecx
    stosw
    jnz  fill_loop_2

SW_Fill_Ret:
%if DRIVER_OSS
    lea  rsi, [MixBuf]
    mov  edi, dword  [oss_fd]
    mov  edx, FSOUND_BlockSize*4
    mov  eax, SYS_write
    syscall
%endif
%if DRIVER_ALSA
    mov  rdi, qword  [hPCM]
    lea  rsi, [MixBuf]
    mov  edx, FSOUND_BlockSize
    call snd_pcm_writei
    test eax, eax
    jns  alsa_write_ok
    mov  rdi, qword  [hPCM]
    call snd_pcm_prepare
alsa_write_ok:
%endif
%if DRIVER_OPENAL
    mov  edi, dword  [oal_bufid]
    mov  esi, AL_FORMAT_STEREO16
    lea  rdx, [MixBuf]
    mov  ecx, FSOUND_BlockSize*4
    mov  r8d, FSOUND_MixRate
    call alBufferData
    mov  edi, dword  [oal_source]
    mov  esi, 1
    lea  rdx, [oal_bufid]
    call alSourceQueueBuffers
%endif

    mov  eax, dword  [uFMOD_FillBlk]
    inc  eax
%if DRIVER_OSS
    cmp  eax, dword  [oss_numblocks]
%else
    cmp  eax, totalblocks
%endif
    jl   sw_store_blk
    xor  eax, eax
sw_store_blk:
    mov  dword  [uFMOD_FillBlk], eax
%if INFO_API_ON
    shr  ebp, FSOUND_Block
    shl  ebx, 16-FSOUND_Block
    mov  bx, bp
    lea  r10, [tInfo]
    mov  dword  [r10 + rax*8], ebx
%endif

    add  rsp, 72
    pop  r15
    pop  r14
    pop  r13
    pop  r12
    pop  rdi
    pop  rsi
    pop  rbx
    pop  rbp
    ret

; ------------------------------------------------------------------
; Generated from src/linux/linux_api64.inc by tools/masm2nasm.py (nasm) -- do not edit.
; ------------------------------------------------------------------
; LINUX_API64.INC
; ----------------
; uFMOD x64 Linux: common public API (System V ABI).

global uFMOD_Jump2Pattern
uFMOD_Jump2Pattern:
    lea  r10, [_mod]
    movzx eax, di
    mov  dword  [r10 + uF_MOD_nextrow], 0
    cmp  ax, word  [r10 + uF_MOD_numorders]
    sbb  edx, edx
    and  eax, edx
    mov  dword  [r10 + uF_MOD_nextorder], eax
    ret

global uFMOD_SetVolume
uFMOD_SetVolume:
    cmp  edi, 25
    jbe  setvol_ok
    mov  edi, 25
setvol_ok:
    lea  r10, [vol_scale]
    movzx eax, word  [r10 + rdi*2]
    mov  dword  [ufmod_vol], eax
    ret

global uFMOD_Pause
uFMOD_Pause:
    mov  byte  [ufmod_pause_], 1
    ret

global uFMOD_Resume
uFMOD_Resume:
    mov  byte  [ufmod_pause_], 0
    ret

global uFMOD_GetStats
uFMOD_GetStats:
    mov  ecx, 8
    jmp  get_stats_common

global uFMOD_GetRowOrder
uFMOD_GetRowOrder:
    mov  ecx, 12
get_stats_common:
    lea  r10, [RealBlock]
    mov  eax, dword  [r10]
    add  r10, rcx
    mov  eax, dword  [r10 + rax*8]
    ret

global uFMOD_GetTime
uFMOD_GetTime:
    mov  eax, dword  [time_ms]
    ret

global uFMOD_GetTitle
uFMOD_GetTitle:
    lea  rax, [szTtl]
    ret
