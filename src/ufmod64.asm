; UFMOD64.ASM
; -----------
; uFMOD x64 port: platform layer (Windows x64).

; DirectSound IDirectSoundBuffer vtable byte offsets on x64
DSVT_GetCurrentPosition EQU 32
DSVT_Lock               EQU 88
DSVT_Play               EQU 96
DSVT_SetCurrentPosition EQU 104
DSVT_Stop               EQU 144
DSVT_Unlock             EQU 152
DSVT_Restore            EQU 160

DSERR_BUFFERLOST        EQU 88780096h

; OpenAL constants (AL 1.1)
AL_FORMAT_STEREO16      EQU 1103h
AL_BUFFER               EQU 1009h
AL_SOURCE_STATE         EQU 1010h
AL_PLAYING              EQU 1012h
AL_BUFFERS_PROCESSED    EQU 1016h

; ------------------------------------------------------------------ ALLOC
; EAX = bytes; returns RAX = pointer or 0
alloc:
    push rbp
    mov  rbp, rsp
    sub  rsp, 32
    mov  r8d, eax
    mov  edx, 9                 ; HEAP_ZERO_MEMORY | HEAP_NO_SERIALIZE
    mov  rcx, qword ptr [hHeap]
    call HeapAlloc
    leave
    ret

; ------------------------------------------------------- MEMORY CALLBACKS
mem_open:
    ret

; RAX = buffer, EDX = size
mem_read:
    push rdi
    mov  rdi, rax
    mov  eax, dword ptr [mmf_len]
    mov  ecx, edx
    add  edx, dword ptr [mmf_pos]
    cmp  edx, eax
    jl   mem_copy
    sub  eax, dword ptr [mmf_pos]
    xchg eax, ecx
mem_copy:
    test ecx, ecx
    jle  mem_read_R
    mov  eax, dword ptr [mmf_pos]
    add  rax, qword ptr [mmf_ptr]
    mov  dword ptr [mmf_pos], edx
mem_do_copy:
    mov  dl, byte ptr [rax]
    mov  byte ptr [rdi], dl
    inc  rax
    inc  rdi
    dec  ecx
    jnz  mem_do_copy
mem_read_R:
    pop  rdi
    ret

; ----------------------------------------------------- RESOURCE CALLBACKS
IF XM_RC_ON
; RSI = resource name
res_open:
    push rbp
    mov  rbp, rsp
    push rbx
    sub  rsp, 40
    mov  rbx, rsi
    mov  rcx, qword ptr [mmf_module]
    mov  rdx, rbx
    mov  r8d, 10                ; RT_RCDATA
    call FindResourceA
    test rax, rax
    jz   res_open_fail
    mov  rbx, rax               ; hResInfo
    mov  rcx, qword ptr [mmf_module]
    mov  rdx, rbx
    call SizeofResource
    mov  dword ptr [mmf_len], eax
    mov  dword ptr [mmf_pos], 0
    mov  rcx, qword ptr [mmf_module]
    mov  rdx, rbx
    call LoadResource
    mov  qword ptr [mmf_ptr], rax
    jmp  res_open_done
res_open_fail:
    mov  dword ptr [mmf_len], 0
    mov  qword ptr [mmf_ptr], 0
res_open_done:
    add  rsp, 40
    pop  rbx
    pop  rbp
    ret
ENDIF

; --------------------------------------------------------- FILE CALLBACKS
IF XM_FILE_ON
; RSI = filename
file_open:
    push rbp
    mov  rbp, rsp
    sub  rsp, 64
    mov  rcx, rsi               ; lpFileName
    mov  edx, 80000000h         ; GENERIC_READ
    mov  r8d, 1                 ; FILE_SHARE_READ
    xor  r9d, r9d               ; lpSecurityAttributes
    mov  qword ptr [rsp+32], 3  ; OPEN_EXISTING
    mov  qword ptr [rsp+40], 80h; FILE_ATTRIBUTE_NORMAL
    mov  qword ptr [rsp+48], 0  ; hTemplateFile
    call CreateFileA
    cmp  rax, -1
    jne  file_open_ok
    xor  eax, eax
file_open_ok:
    mov  qword ptr [hFile], rax
    mov  dword ptr [mmf_len], -1
    mov  dword ptr [mmf_pos], 0
    mov  dword ptr [mmf_cache], 1   ; force the first read to fill the cache
    leave
    ret

; ECX = file offset, RDI = buffer, ESI = byte count
do_fread:
    push rbp
    mov  rbp, rsp
    sub  rsp, 64
    mov  r10d, ecx
    mov  rcx, qword ptr [hFile]
    mov  edx, r10d              ; lDistanceToMove
    xor  r8d, r8d               ; lpDistanceToMoveHigh = NULL
    xor  r9d, r9d               ; FILE_BEGIN
    call SetFilePointer
    mov  rcx, qword ptr [hFile]
    mov  rdx, rdi
    mov  r8d, esi
    lea  r9, [rsp+48]           ; &bytesRead
    mov  qword ptr [rsp+32], 0  ; lpOverlapped
    mov  dword ptr [rsp+48], 0
    call ReadFile
    leave
    ret

; RAX = buffer, EDX = size
file_read:
    push rbx
    push rbp
    push rsi
    push rdi
    mov  rdi, rax
    sub  rsp, 8                  ; keep RSP 16-byte aligned for do_fread
    cmp  qword ptr [hFile], 0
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
    mov  eax, dword ptr [mmf_pos]
    sub  eax, dword ptr [mmf_cache]
    js   file_read_cache_done
    mov  ecx, FSOUND_BlockSize*8
    sub  ecx, eax
    jle  file_read_cache_done
    lea  rsi, MixBuf
    add  rsi, rax
    sub  edx, ecx
    jns  file_read_do_cache
    add  ecx, edx
file_read_do_cache:
    add  dword ptr [mmf_pos], ecx
    rep  movsb
    test edx, edx
    jle  file_read_done
file_read_cache_done:
    ; FS batch read
    mov  ecx, edx
    add  ecx, dword ptr [mmf_pos]
    and  ecx, 0FFFFE000h
    sub  ecx, dword ptr [mmf_pos]
    jle  file_read_fs_done
    sub  edx, ecx
    mov  esi, ecx
    push rdx
    mov  eax, dword ptr [mmf_pos]
    add  dword ptr [mmf_pos], ecx
    mov  ecx, eax
    call do_fread
    add  rdi, rsi
    pop  rdx
file_read_fs_done:
    mov  ecx, dword ptr [mmf_pos]
    push rdi
    and  ecx, 0FFFFE000h
    push rdx
    mov  dword ptr [mmf_cache], ecx
    mov  esi, FSOUND_BlockSize*8
    lea  rdi, MixBuf
    call do_fread
    pop  rdx
    pop  rdi
    jmp  file_read_begin

file_close:
    push rbp
    mov  rbp, rsp
    sub  rsp, 32
    mov  rcx, qword ptr [hFile]
    test rcx, rcx
    jz   file_close_done
    call CloseHandle
    mov  qword ptr [hFile], 0
file_close_done:
    leave
    ret
ENDIF

; --------------------------------------------------------------- LSEEK
; EAX = pos, ECX = org, ZF = (org == 0)
uFMOD_lseek:
    lea  rdx, mmf_pos
    jz   lseek_mem_ok
    add  eax, dword ptr [rdx]
lseek_mem_ok:
IF CHK4VALIDITY
    test eax, eax
    js   lseek_R
    cmp  eax, dword ptr [mmf_len]
    ja   lseek_R
ENDIF
    mov  dword ptr [rdx], eax
lseek_R:
    ret

; ------------------------------------------------------------- PLAY SONG
EXPORTcc DRIVER_DIRECTSOUND, uFMOD_DSPlaySong
EXPORTcc DRIVER_OPENAL,      uFMOD_OALPlaySong
EXPORTcc DRIVER_WINMM,       uFMOD_PlaySong

    push rbp
    mov  rbp, rsp
    push rbx
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15
    sub  rsp, 72

    mov  r12, rcx               ; lpXM
    mov  r13, rdx               ; param
    mov  r14d, r8d              ; fdwSong
IF DRIVER_DIRECTSOUND
    mov  r15, r9                ; IDirectSoundBuffer
ENDIF
IF DRIVER_OPENAL
    mov  r15, r9                ; OpenAL source name
ENDIF

    call uFMOD_FreeSong
IF DRIVER_OPENAL
    ; generate the streaming buffers and bind the caller's source
    test r15, r15
    jz   play_fail
    mov  ecx, totalblocks
    lea  rdx, databuf
    call alGenBuffers
    mov  qword ptr [hWaveOut], r15
ENDIF
    test r12, r12
    jz   play_fail

    ; reset mmf state / select callbacks
    mov  dword ptr [mmf_pos], 0
    mov  dword ptr [mmf_cache], 0
    mov  qword ptr [mmf_ptr], 0
    test r14b, XM_MEMORY
    jz   play_not_memory
    mov  dword ptr [mmf_len], r13d
    mov  qword ptr [mmf_ptr], r12
    lea  rax, mem_open
    mov  qword ptr [uFMOD_fopen], rax
    lea  rax, mem_read
    mov  qword ptr [uFMOD_fread], rax
    lea  rax, mem_open
    mov  qword ptr [uFMOD_fclose], rax
    jmp  play_callbacks_set
play_not_memory:
    test r14b, XM_FILE
    jz   play_resource
IF XM_FILE_ON
    mov  dword ptr [mmf_len], -1
    lea  rax, file_open
    mov  qword ptr [uFMOD_fopen], rax
    lea  rax, file_read
    mov  qword ptr [uFMOD_fread], rax
    lea  rax, file_close
    mov  qword ptr [uFMOD_fclose], rax
ELSE
    jmp  play_fail
ENDIF
    jmp  play_callbacks_set
play_resource:
IF XM_RC_ON
    mov  qword ptr [mmf_module], r13
    lea  rax, res_open
    mov  qword ptr [uFMOD_fopen], rax
    lea  rax, mem_read
    mov  qword ptr [uFMOD_fread], rax
    lea  rax, mem_open
    mov  qword ptr [uFMOD_fclose], rax
ELSE
    jmp  play_fail
ENDIF
play_callbacks_set:

    ; flags
    xor  eax, eax
    test r14b, XM_NOLOOP
    setnz al
    mov  byte ptr [ufmod_noloop], al
    xor  eax, eax
    test r14b, XM_SUSPENDED
    setnz al
    mov  byte ptr [ufmod_pause_], al

IF VOL_CONTROL_ON
    cmp  dword ptr [ufmod_vol], 0
    jne  play_vol_ok
    mov  dword ptr [ufmod_vol], 32768
play_vol_ok:
ENDIF

    ; create heap
    xor  ecx, ecx
    xor  edx, edx
    xor  r8d, r8d
    call HeapCreate
    mov  qword ptr [hHeap], rax
    test rax, rax
    jz   play_fail

IF DRIVER_WINMM
    ; waveOutOpen(&hWaveOut, WAVE_MAPPER, &pcm, 0, 0, 0)
    lea  rcx, hWaveOut
    mov  rdx, -1
    lea  r8, pcm
    xor  r9d, r9d
    mov  qword ptr [rsp+32], 0
    mov  qword ptr [rsp+40], 0
    call waveOutOpen
    test eax, eax
    jnz  play_fail
ENDIF
IF DRIVER_DIRECTSOUND
    mov  qword ptr [hWaveOut], r15
    test r15, r15
    jz   play_fail
ENDIF

    ; load the song
    mov  rsi, r12
    call LoadXM
    mov  ebx, eax
    call qword ptr [uFMOD_fclose]
    test ebx, ebx
    jz   play_fail

IF DRIVER_WINMM
    ; prepare the looping WAVEHDR
    lea  rsi, MixBlock
    mov  dword ptr [rsi + uF_WMMBlock_dwBufferLength], FSOUND_BufferSize*4
    or   dword ptr [rsi + uF_WMMBlock_dwLoops], -1
    lea  rax, databuf
    mov  qword ptr [rsi + uF_WMMBlock_lpData], rax
    mov  dword ptr [rsi + uF_WMMBlock_dwFlags], 12
    mov  rcx, qword ptr [hWaveOut]
    mov  rdx, rsi
    mov  r8d, uF_WMMBlock_size
    call waveOutPrepareHeader
ENDIF

    ; prefill all blocks
    xor  edi, edi
play_prefill:
IF DRIVER_OPENAL
    mov  eax, dword ptr [uFMOD_FillBlk]
    lea  r10, databuf
    mov  eax, dword ptr [r10 + rax*4]
    mov  dword ptr [oal_bufid], eax
    call alGetError
    test eax, eax
    jnz  play_fail
ENDIF
    call uFMOD_SW_Fill
    cmp  dword ptr [uFMOD_FillBlk], edi
    jnz  play_prefill
    mov  dword ptr [SW_Exit], 0

IF DRIVER_DIRECTSOUND
    ; Play(this, 0, 0, DSBPLAY_LOOPING)
    mov  rcx, qword ptr [hWaveOut]
    xor  edx, edx
    xor  r8d, r8d
    mov  r9d, 1
    mov  rax, qword ptr [rcx]
    call qword ptr [rax + DSVT_Play]
    test eax, eax
    js   play_fail
ENDIF
IF DRIVER_WINMM
    mov  rcx, qword ptr [hWaveOut]
    lea  rdx, MixBlock
    mov  r8d, uF_WMMBlock_size
    call waveOutWrite
    test eax, eax
    jnz  play_fail
ENDIF

    ; start the mixer thread
    xor  ecx, ecx
    xor  edx, edx
    lea  r8, uFMOD_Thread
    xor  r9d, r9d
    mov  qword ptr [rsp+32], 0
    lea  rax, [rsp+48]
    mov  qword ptr [rsp+40], rax
    mov  dword ptr [rsp+48], 0
    call CreateThread
    test rax, rax
    jz   play_fail
    mov  qword ptr [hThread], rax
    mov  rcx, rax
    mov  edx, 15                ; THREAD_PRIORITY_TIME_CRITICAL
    call SetThreadPriority

IF DRIVER_WINMM
    lea  rax, hWaveOut          ; documented: HWAVEOUT* on success
ELSE
    mov  eax, 1                 ; nonzero success for DS/OAL
ENDIF
    jmp  play_exit

play_fail:
    call uFMOD_FreeSong
IF DRIVER_DIRECTSOUND
    mov  eax, -1
ELSE
    xor  eax, eax
ENDIF
play_exit:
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

; ------------------------------------------------------------ FREE SONG
uFMOD_FreeSong:
    push rbp
    mov  rbp, rsp
    push rbx
    push rsi
    push rdi
    sub  rsp, 40

    mov  rbx, qword ptr [hThread]
    test rbx, rbx
    jz   free_thread_done
    mov  dword ptr [SW_Exit], 1
    mov  rcx, rbx
    mov  edx, 0FFFFFFFFh        ; INFINITE
    call WaitForSingleObject
    mov  rcx, rbx
    call CloseHandle
free_thread_done:
    mov  qword ptr [hThread], 0
    mov  dword ptr [uFMOD_FillBlk], 0

    mov  rdi, qword ptr [hWaveOut]
    test rdi, rdi
    jz   free_snd_closed
    mov  qword ptr [hWaveOut], 0

IF DRIVER_DIRECTSOUND
    mov  rax, qword ptr [rdi]
    mov  rcx, rdi
    call qword ptr [rax + DSVT_Stop]
    mov  rax, qword ptr [rdi]
    mov  rcx, rdi
    xor  edx, edx
    call qword ptr [rax + DSVT_SetCurrentPosition]
ENDIF
IF DRIVER_WINMM
    mov  rcx, rdi
    call waveOutReset
    mov  rcx, rdi
    lea  rdx, MixBlock
    mov  r8d, uF_WMMBlock_size
    call waveOutUnprepareHeader
    mov  rcx, rdi
    call waveOutClose
ENDIF
IF DRIVER_OPENAL
    mov  ecx, edi
    call alSourceStop
    mov  ecx, edi
    mov  edx, AL_BUFFER
    xor  r8d, r8d
    call alSourcei
    mov  ecx, totalblocks
    lea  rdx, databuf
    call alDeleteBuffers
ENDIF
free_snd_closed:
    mov  rax, qword ptr [hHeap]
    test rax, rax
    jz   free_R
    mov  qword ptr [hHeap], 0
    mov  rcx, rax
    call HeapDestroy
free_R:
IF INFO_API_ON
    lea  rdi, RealBlock
    mov  ecx, uF_STATS_size*totalblocks/4+4
    xor  eax, eax
    rep  stosd
    lea  rdi, szTtl
    mov  ecx, 64/4
    xor  eax, eax
    rep  stosd
ENDIF
    add  rsp, 40
    pop  rdi
    pop  rsi
    pop  rbx
    pop  rbp
IF DRIVER_DIRECTSOUND
    mov  eax, -1
ELSE
    xor  eax, eax
ENDIF
    ret

; --------------------------------------------------------------- THREAD
uFMOD_Thread:
    push rbp
    mov  rbp, rsp
    push rbx
    push rsi
    push rdi
    sub  rsp, 40

thread_loop_1:
IF DRIVER_DIRECTSOUND
    mov  rcx, qword ptr [hWaveOut]
    lea  rdx, ds_playcursor
    xor  r8d, r8d
    mov  rax, qword ptr [rcx]
    call qword ptr [rax + DSVT_GetCurrentPosition]
    mov  esi, dword ptr [ds_playcursor]
    shr  esi, FSOUND_Block+2
    and  esi, fragmentsmask
ENDIF
IF DRIVER_WINMM
    mov  dword ptr [mmt], 4     ; TIME_MS
    mov  rcx, qword ptr [hWaveOut]
    lea  rdx, mmt
    mov  r8d, 12
    call waveOutGetPosition
    mov  esi, dword ptr [mmt+4]
    shr  esi, FSOUND_Block+2
    and  esi, fragmentsmask
ENDIF
IF DRIVER_OPENAL
    mov  ecx, dword ptr [hWaveOut]
    mov  edx, AL_SOURCE_STATE
    lea  r8, oal_value
    call alGetSourcei
    cmp  dword ptr [oal_value], AL_PLAYING
    je   oal_source_playing
    mov  ecx, dword ptr [hWaveOut]
    call alSourcePlay
oal_source_playing:
    mov  dword ptr [oal_value], 0
    mov  ecx, dword ptr [hWaveOut]
    mov  edx, AL_BUFFERS_PROCESSED
    lea  r8, oal_value
    call alGetSourcei
    mov  esi, dword ptr [oal_value]
ENDIF
thread_loop_2:
    mov  ecx, 5
    call Sleep
    cmp  dword ptr [SW_Exit], 0
    jne  thread_exit
IF DRIVER_OPENAL
    dec  esi
    js   thread_loop_1
    mov  ecx, dword ptr [hWaveOut]
    mov  edx, 1
    lea  r8, oal_bufid
    call alSourceUnqueueBuffers
ELSE
    cmp  dword ptr [uFMOD_FillBlk], esi
    je   thread_loop_1
ENDIF
IF INFO_API_ON
    cmp  byte ptr [ufmod_pause_], 0
    jne  thread_realblock_ok
    inc  byte ptr [RealBlock]
    cmp  byte ptr [RealBlock], totalblocks
    jl   thread_realblock_ok
    mov  byte ptr [RealBlock], 0
thread_realblock_ok:
ENDIF
    lea  rax, thread_loop_2
    push rax
    jmp  uFMOD_SW_Fill           ; returns to thread_loop_2

thread_exit:
    add  rsp, 40
    pop  rdi
    pop  rsi
    pop  rbx
    pop  rbp
    xor  eax, eax
    ret

; ------------------------------------------------------------- SW FILL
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
    lea  rdi, MixBuf
    xor  eax, eax
    rep  stosd
    lea  r15, MixBuf
    mov  r14, r15
    lea  rsi, _mod+36

IF PAUSE_RESUME_ON
    cmp  byte ptr [ufmod_pause_], al
    mov  ebp, eax
    jne  do_swfill
ENDIF
    mov  ebp, FSOUND_BlockSize
    mov  ebx, dword ptr [rsi + uF_MOD_mixer_samplesleft-36]

fill_loop_1:
    test ebx, ebx
    jnz  mixedleft_nz
    cmp  dword ptr [rsi + uF_MOD_tick-36], ebx
    mov  rcx, qword ptr [rsi + uF_MOD_pattern-36]
    jne  update_effects
    dec  ebx
    mov  edx, dword ptr [rsi + uF_MOD_nextorder-36]
    mov  eax, dword ptr [rsi + uF_MOD_nextrow-36]
    mov  dword ptr [rsi + uF_MOD_nextorder-36], ebx
    test edx, edx
    mov  dword ptr [rsi + uF_MOD_nextrow-36], ebx
    jl   fill_nextrow
    mov  dword ptr [rsi + uF_MOD_order-36], edx
fill_nextrow:
    test eax, eax
    jl   update_note
    mov  dword ptr [rsi + uF_MOD_row-36], eax
update_note:
    call DoNote                  ; EBX returns pattern pointer
IF ROWCOMMANDS_ON
    cmp  dword ptr [rsi + uF_MOD_nextrow-36], -1
    jne  inc_tick
ENDIF
    mov  eax, dword ptr [rsi + uF_MOD_row-36]
    inc  eax
    cmp  ax, word ptr [rbx]
    jl   set_nextrow
    mov  edx, dword ptr [rsi + uF_MOD_order-36]
    movzx ecx, word ptr [rsi + uF_MOD_numorders-36]
    inc  edx
    xor  eax, eax
    cmp  edx, ecx
    jl   set_nextorder
IF NOLOOP_ON
    cmp  byte ptr [ufmod_noloop], al
    je   set_restart
    mov  dword ptr [SW_Exit], 1
    ; stop the output device so the last buffer does not loop forever
IF DRIVER_WINMM
    mov  rcx, qword ptr [hWaveOut]
    call waveOutReset
ENDIF
IF DRIVER_DIRECTSOUND
    mov  rcx, qword ptr [hWaveOut]
    mov  rax, qword ptr [rcx]
    call qword ptr [rax + DSVT_Stop]
ENDIF
    jmp  inc_tick
set_restart:
ENDIF
    movzx edx, word ptr [rsi + uF_MOD_restart-36]
    cmp  edx, ecx
    sbb  ecx, ecx
    and  edx, ecx
set_nextorder:
    mov  dword ptr [rsi + uF_MOD_nextorder-36], edx
set_nextrow:
    mov  dword ptr [rsi + uF_MOD_nextrow-36], eax
    jmp  inc_tick
update_effects:
    call DoEffs
inc_tick:
    mov  eax, dword ptr [rsi + uF_MOD_speed-36]
    mov  ebx, dword ptr [rsi + uF_MOD_mixer_samplespertick-36]
    inc  dword ptr [rsi + uF_MOD_tick-36]
IF PATTERNDELAY_ON
    add  eax, dword ptr [rsi + uF_MOD_patterndelay-36]
ENDIF
    cmp  dword ptr [rsi + uF_MOD_tick-36], eax
    jl   mixedleft_nz
IF PATTERNDELAY_ON
    and  dword ptr [rsi + uF_MOD_patterndelay-36], 0
ENDIF
    and  dword ptr [rsi + uF_MOD_tick-36], 0
mixedleft_nz:
    mov  edi, ebp
    cmp  ebx, edi
    jae  fill_ramp
    mov  edi, ebx
fill_ramp:
    sub  ebp, edi
    lea  r8, [r14 + rdi*8]           ; tail for Ramp
    mov  rdx, r14
    call Ramp                        ; preserves R14 and RDI
    lea  r14, [r14 + rdi*8]          ; advance to tail
IF INFO_API_ON
    lea  eax, [rdi+rdi*4]
    cdq
    shl  eax, 2
    mov  ecx, FSOUND_MixRate/50
    div  ecx
    add  dword ptr [time_ms], eax
ENDIF
    sub  ebx, edi
    test ebp, ebp
    jnz  fill_loop_1
    mov  dword ptr [rsi + uF_MOD_mixer_samplesleft-36], ebx
IF INFO_API_ON
    mov  eax, dword ptr [uFMOD_FillBlk]
    lea  r10, tInfo
    lea  rdx, [r10 + rax*8 + 4]
    mov  ecx, dword ptr [rsi + uF_MOD_row-36]
    or   ecx, dword ptr [rsi + uF_MOD_order-2-36]
    mov  dword ptr [rdx], ecx
ENDIF

do_swfill:
    mov  rsi, r15
    xor  ebx, ebx
    xor  ebp, ebp
IF DRIVER_DIRECTSOUND
    ; Lock the output buffer
    mov  eax, dword ptr [uFMOD_FillBlk]
    shl  eax, FSOUND_Block+2
    mov  dword ptr [ds_bytes1], 0
    mov  rcx, qword ptr [hWaveOut]
    mov  edx, eax
    mov  r8d, FSOUND_BlockSize*4
    lea  r9, ds_ptr1
    lea  r10, ds_bytes1
    mov  qword ptr [rsp+32], r10
    mov  qword ptr [rsp+40], 0
    mov  qword ptr [rsp+48], 0
    mov  qword ptr [rsp+56], 0
    mov  rax, qword ptr [rcx]
    call qword ptr [rax + DSVT_Lock]
    test eax, eax
    jns  DS_lock_ok
    cmp  eax, DSERR_BUFFERLOST
    jne  DS_R
    mov  rcx, qword ptr [hWaveOut]
    mov  rax, qword ptr [rcx]
    call qword ptr [rax + DSVT_Restore]
    jmp  DS_R
DS_lock_ok:
    mov  ecx, dword ptr [ds_bytes1]
    mov  rdi, qword ptr [ds_ptr1]
    shr  ecx, 1
    jz   SW_Fill_Ret
ENDIF
IF DRIVER_WINMM
    mov  eax, dword ptr [uFMOD_FillBlk]
    shl  eax, FSOUND_Block+2
    lea  rdi, databuf
    add  rdi, rax
    mov  ecx, FSOUND_BlockSize*2
ENDIF
IF DRIVER_OPENAL
    mov  rdi, r15                    ; clip straight into MixBuf
    mov  ecx, FSOUND_BlockSize*2
ENDIF

fill_loop_2:
    lodsd
IF INFO_API_ON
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
IF VOL_CONTROL_ON
    mul  dword ptr [ufmod_vol]
    shr  eax, 15
ENDIF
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
ELSE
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
IF VOL_CONTROL_ON
    mul  dword ptr [ufmod_vol]
    shr  eax, 15
ENDIF
    xor  eax, ebx
    sub  eax, ebx
ENDIF
    dec  ecx
    stosw
    jnz  fill_loop_2

SW_Fill_Ret:
IF DRIVER_DIRECTSOUND
    mov  rcx, qword ptr [hWaveOut]
    mov  rdx, qword ptr [ds_ptr1]
    mov  r8d, dword ptr [ds_bytes1]
    xor  r9d, r9d
    mov  qword ptr [rsp+32], 0
    mov  rax, qword ptr [rcx]
    call qword ptr [rax + DSVT_Unlock]
DS_R:
ENDIF
IF DRIVER_OPENAL
    ; upload the mixed block and queue it on the source
    mov  ecx, dword ptr [oal_bufid]
    mov  edx, AL_FORMAT_STEREO16
    lea  r8, MixBuf
    mov  r9d, FSOUND_BlockSize*4
    mov  dword ptr [rsp+32], FSOUND_MixRate
    call alBufferData
    mov  ecx, dword ptr [hWaveOut]
    mov  edx, 1
    lea  r8, oal_bufid
    call alSourceQueueBuffers
ENDIF
    mov  eax, dword ptr [uFMOD_FillBlk]
    inc  eax
    cmp  eax, totalblocks
    jl   sw_store_blk
    xor  eax, eax
sw_store_blk:
    mov  dword ptr [uFMOD_FillBlk], eax
IF INFO_API_ON
    shr  ebp, FSOUND_Block
    shl  ebx, 16-FSOUND_Block
    mov  bx, bp
    lea  r10, tInfo
    mov  dword ptr [r10 + rax*8], ebx
ENDIF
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

; ---------------------------------------------------------- PUBLIC API
IF JUMP_TO_PAT_ON
PUBLIC uFMOD_Jump2Pattern
uFMOD_Jump2Pattern:
    lea  r10, _mod
    movzx eax, cx
    and  dword ptr [r10 + uF_MOD_nextrow], 0
    cmp  ax, word ptr [r10 + uF_MOD_numorders]
    sbb  edx, edx
    and  eax, edx
    mov  dword ptr [r10 + uF_MOD_nextorder], eax
    ret
ENDIF

IF VOL_CONTROL_ON
PUBLIC uFMOD_SetVolume
uFMOD_SetVolume:
    cmp  ecx, 25
    jbe  setvol_ok
    mov  ecx, 25
setvol_ok:
    lea  r10, vol_scale
    movzx eax, word ptr [r10 + rcx*2]
    mov  dword ptr [ufmod_vol], eax
    ret
ENDIF

IF PAUSE_RESUME_ON
PUBLIC uFMOD_Pause
uFMOD_Pause:
    mov  byte ptr [ufmod_pause_], 1
    ret

PUBLIC uFMOD_Resume
uFMOD_Resume:
    mov  byte ptr [ufmod_pause_], 0
    ret
ENDIF

IF INFO_API_ON
PUBLIC uFMOD_GetStats
uFMOD_GetStats:
    mov  ecx, 8
    jmp  get_stats_common

PUBLIC uFMOD_GetRowOrder
uFMOD_GetRowOrder:
    mov  ecx, 12
get_stats_common:
    lea  r10, RealBlock
    mov  eax, dword ptr [r10]
    add  r10, rcx
    mov  eax, dword ptr [r10 + rax*8]
    ret

PUBLIC uFMOD_GetTime
uFMOD_GetTime:
    mov  eax, dword ptr [time_ms]
    ret

PUBLIC uFMOD_GetTitle
uFMOD_GetTitle:
    lea  rax, szTtl
    ret
ENDIF

; -------------------------------------------------------------- DllMain
PUBLIC DllEntry
DllEntry:
    cmp  edx, 0                 ; DLL_PROCESS_DETACH
    jne  dll_entry_ok
    sub  rsp, 40
    call uFMOD_FreeSong
    add  rsp, 40
dll_entry_ok:
    mov  eax, 1
    ret
