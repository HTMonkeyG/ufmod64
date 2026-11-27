; ------------------------------------------------------------------
; Generated from src/ufmod64.asm by tools/masm2nasm.py (fasm) -- do not edit.
; ------------------------------------------------------------------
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
    mov  edx, 9; HEAP_ZERO_MEMORY | HEAP_NO_SERIALIZE
    mov  rcx, qword  [hHeap]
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

; ----------------------------------------------------- RESOURCE CALLBACKS
if XM_RC_ON
; RSI = resource name
res_open:
    push rbp
    mov  rbp, rsp
    push rbx
    sub  rsp, 40
    mov  rbx, rsi
    mov  rcx, qword  [mmf_module]
    mov  rdx, rbx
    mov  r8d, 10; RT_RCDATA
    call FindResourceA
    test rax, rax
    jz   res_open_fail
    mov  rbx, rax; hResInfo
    mov  rcx, qword  [mmf_module]
    mov  rdx, rbx
    call SizeofResource
    mov  dword  [mmf_len], eax
    mov  dword  [mmf_pos], 0
    mov  rcx, qword  [mmf_module]
    mov  rdx, rbx
    call LoadResource
    mov  qword  [mmf_ptr], rax
    jmp  res_open_done
res_open_fail:
    mov  dword  [mmf_len], 0
    mov  qword  [mmf_ptr], 0
res_open_done:
    add  rsp, 40
    pop  rbx
    pop  rbp
    ret
end if

; --------------------------------------------------------- FILE CALLBACKS
if XM_FILE_ON
; RSI = filename
file_open:
    push rbp
    mov  rbp, rsp
    sub  rsp, 64
    mov  rcx, rsi; lpFileName
    mov  edx, 80000000h; GENERIC_READ
    mov  r8d, 1; FILE_SHARE_READ
    xor  r9d, r9d; lpSecurityAttributes
    mov  qword  [rsp+32], 3; OPEN_EXISTING
    mov  qword  [rsp+40], 80h; FILE_ATTRIBUTE_NORMAL
    mov  qword  [rsp+48], 0; hTemplateFile
    call CreateFileA
    cmp  rax, -1
    jne  file_open_ok
    xor  eax, eax
file_open_ok:
    mov  qword  [hFile], rax
    mov  dword  [mmf_len], -1
    mov  dword  [mmf_pos], 0
    mov  dword  [mmf_cache], 1; force the first read to fill the cache
    leave
    ret

; ECX = file offset, RDI = buffer, ESI = byte count
do_fread:
    push rbp
    mov  rbp, rsp
    sub  rsp, 64
    mov  r10d, ecx
    mov  rcx, qword  [hFile]
    mov  edx, r10d; lDistanceToMove
    xor  r8d, r8d; lpDistanceToMoveHigh = NULL
    xor  r9d, r9d; FILE_BEGIN
    call SetFilePointer
    mov  rcx, qword  [hFile]
    mov  rdx, rdi
    mov  r8d, esi
    lea  r9, [rsp+48]; &bytesRead
    mov  qword  [rsp+32], 0; lpOverlapped
    mov  dword  [rsp+48], 0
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
    sub  rsp, 8; keep RSP 16-byte aligned for do_fread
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
    push rbp
    mov  rbp, rsp
    sub  rsp, 32
    mov  rcx, qword  [hFile]
    test rcx, rcx
    jz   file_close_done
    call CloseHandle
    mov  qword  [hFile], 0
file_close_done:
    leave
    ret
end if

; --------------------------------------------------------------- LSEEK
; EAX = pos, ECX = org, ZF = (org == 0)
uFMOD_lseek:
    lea  rdx, [mmf_pos]
    jz   lseek_mem_ok
    add  eax, dword  [rdx]
lseek_mem_ok:
if CHK4VALIDITY
    test eax, eax
    js   lseek_R
    cmp  eax, dword  [mmf_len]
    ja   lseek_R
end if
    mov  dword  [rdx], eax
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

    mov  r12, rcx; lpXM
    mov  r13, rdx; param
    mov  r14d, r8d; fdwSong
if DRIVER_DIRECTSOUND
    mov  r15, r9; IDirectSoundBuffer
end if
if DRIVER_OPENAL
    mov  r15, r9; OpenAL source name
end if

    call uFMOD_FreeSong
if DRIVER_OPENAL
    ; generate the streaming buffers and bind the caller's source
    test r15, r15
    jz   play_fail
    mov  ecx, totalblocks
    lea  rdx, [databuf]
    call alGenBuffers
    mov  qword  [hWaveOut], r15
end if
    test r12, r12
    jz   play_fail

    ; reset mmf state / select callbacks
    mov  dword  [mmf_pos], 0
    mov  dword  [mmf_cache], 0
    mov  qword  [mmf_ptr], 0
    test r14b, XM_MEMORY
    jz   play_not_memory
    mov  dword  [mmf_len], r13d
    mov  qword  [mmf_ptr], r12
    lea  rax, [mem_open]
    mov  qword  [uFMOD_fopen], rax
    lea  rax, [mem_read]
    mov  qword  [uFMOD_fread], rax
    lea  rax, [mem_open]
    mov  qword  [uFMOD_fclose], rax
    jmp  play_callbacks_set
play_not_memory:
    test r14b, XM_FILE
    jz   play_resource
if XM_FILE_ON
    mov  dword  [mmf_len], -1
    lea  rax, [file_open]
    mov  qword  [uFMOD_fopen], rax
    lea  rax, [file_read]
    mov  qword  [uFMOD_fread], rax
    lea  rax, [file_close]
    mov  qword  [uFMOD_fclose], rax
else
    jmp  play_fail
end if
    jmp  play_callbacks_set
play_resource:
if XM_RC_ON
    mov  qword  [mmf_module], r13
    lea  rax, [res_open]
    mov  qword  [uFMOD_fopen], rax
    lea  rax, [mem_read]
    mov  qword  [uFMOD_fread], rax
    lea  rax, [mem_open]
    mov  qword  [uFMOD_fclose], rax
else
    jmp  play_fail
end if
play_callbacks_set:

    ; flags
    xor  eax, eax
    test r14b, XM_NOLOOP
    setnz al
    mov  byte  [ufmod_noloop], al
    xor  eax, eax
    test r14b, XM_SUSPENDED
    setnz al
    mov  byte  [ufmod_pause_], al

if VOL_CONTROL_ON
    cmp  dword  [ufmod_vol], 0
    jne  play_vol_ok
    mov  dword  [ufmod_vol], 32768
play_vol_ok:
end if

    ; create heap
    xor  ecx, ecx
    xor  edx, edx
    xor  r8d, r8d
    call HeapCreate
    mov  qword  [hHeap], rax
    test rax, rax
    jz   play_fail

if DRIVER_WINMM
    ; waveOutOpen(&hWaveOut, WAVE_MAPPER, &pcm, 0, 0, 0)
    lea  rcx, [hWaveOut]
    mov  rdx, -1
    lea  r8, [pcm]
    xor  r9d, r9d
    mov  qword  [rsp+32], 0
    mov  qword  [rsp+40], 0
    call waveOutOpen
    test eax, eax
    jnz  play_fail
end if
if DRIVER_DIRECTSOUND
    mov  qword  [hWaveOut], r15
    test r15, r15
    jz   play_fail
end if

    ; load the song
    mov  rsi, r12
    call LoadXM
    mov  ebx, eax
    call qword  [uFMOD_fclose]
    test ebx, ebx
    jz   play_fail

if DRIVER_WINMM
    ; prepare the looping WAVEHDR
    lea  rsi, [MixBlock]
    mov  dword  [rsi + uF_WMMBlock_dwBufferLength], FSOUND_BufferSize*4
    or   dword  [rsi + uF_WMMBlock_dwLoops], -1
    lea  rax, [databuf]
    mov  qword  [rsi + uF_WMMBlock_lpData], rax
    mov  dword  [rsi + uF_WMMBlock_dwFlags], 12
    mov  rcx, qword  [hWaveOut]
    mov  rdx, rsi
    mov  r8d, uF_WMMBlock_size
    call waveOutPrepareHeader
end if

    ; prefill all blocks
    xor  edi, edi
play_prefill:
if DRIVER_OPENAL
    mov  eax, dword  [uFMOD_FillBlk]
    lea  r10, [databuf]
    mov  eax, dword  [r10 + rax*4]
    mov  dword  [oal_bufid], eax
    call alGetError
    test eax, eax
    jnz  play_fail
end if
    call uFMOD_SW_Fill
    cmp  dword  [uFMOD_FillBlk], edi
    jnz  play_prefill
    mov  dword  [SW_Exit], 0

if DRIVER_DIRECTSOUND
    ; Play(this, 0, 0, DSBPLAY_LOOPING)
    mov  rcx, qword  [hWaveOut]
    xor  edx, edx
    xor  r8d, r8d
    mov  r9d, 1
    mov  rax, qword  [rcx]
    call qword  [rax + DSVT_Play]
    test eax, eax
    js   play_fail
end if
if DRIVER_WINMM
    mov  rcx, qword  [hWaveOut]
    lea  rdx, [MixBlock]
    mov  r8d, uF_WMMBlock_size
    call waveOutWrite
    test eax, eax
    jnz  play_fail
end if

    ; start the mixer thread
    xor  ecx, ecx
    xor  edx, edx
    lea  r8, [uFMOD_Thread]
    xor  r9d, r9d
    mov  qword  [rsp+32], 0
    lea  rax, [rsp+48]
    mov  qword  [rsp+40], rax
    mov  dword  [rsp+48], 0
    call CreateThread
    test rax, rax
    jz   play_fail
    mov  qword  [hThread], rax
    mov  rcx, rax
    mov  edx, 15; THREAD_PRIORITY_TIME_CRITICAL
    call SetThreadPriority

if DRIVER_WINMM
    lea  rax, [hWaveOut]; documented: HWAVEOUT* on success
else
    mov  eax, 1; nonzero success for DS/OAL
end if
    jmp  play_exit

play_fail:
    call uFMOD_FreeSong
if DRIVER_DIRECTSOUND
    mov  eax, -1
else
    xor  eax, eax
end if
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

    mov  rbx, qword  [hThread]
    test rbx, rbx
    jz   free_thread_done
    mov  dword  [SW_Exit], 1
    mov  rcx, rbx
    mov  edx, 0FFFFFFFFh; INFINITE
    call WaitForSingleObject
    mov  rcx, rbx
    call CloseHandle
free_thread_done:
    mov  qword  [hThread], 0
    mov  dword  [uFMOD_FillBlk], 0

    mov  rdi, qword  [hWaveOut]
    test rdi, rdi
    jz   free_snd_closed
    mov  qword  [hWaveOut], 0

if DRIVER_DIRECTSOUND
    mov  rax, qword  [rdi]
    mov  rcx, rdi
    call qword  [rax + DSVT_Stop]
    mov  rax, qword  [rdi]
    mov  rcx, rdi
    xor  edx, edx
    call qword  [rax + DSVT_SetCurrentPosition]
end if
if DRIVER_WINMM
    mov  rcx, rdi
    call waveOutReset
    mov  rcx, rdi
    lea  rdx, [MixBlock]
    mov  r8d, uF_WMMBlock_size
    call waveOutUnprepareHeader
    mov  rcx, rdi
    call waveOutClose
end if
if DRIVER_OPENAL
    mov  ecx, edi
    call alSourceStop
    mov  ecx, edi
    mov  edx, AL_BUFFER
    xor  r8d, r8d
    call alSourcei
    mov  ecx, totalblocks
    lea  rdx, [databuf]
    call alDeleteBuffers
end if
free_snd_closed:
    mov  rax, qword  [hHeap]
    test rax, rax
    jz   free_R
    mov  qword  [hHeap], 0
    mov  rcx, rax
    call HeapDestroy
free_R:
if INFO_API_ON
    lea  rdi, [RealBlock]
    mov  ecx, uF_STATS_size*totalblocks/4+4
    xor  eax, eax
    rep  stosd
    lea  rdi, [szTtl]
    mov  ecx, 64/4
    xor  eax, eax
    rep  stosd
end if
    add  rsp, 40
    pop  rdi
    pop  rsi
    pop  rbx
    pop  rbp
if DRIVER_DIRECTSOUND
    mov  eax, -1
else
    xor  eax, eax
end if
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
if DRIVER_DIRECTSOUND
    mov  rcx, qword  [hWaveOut]
    lea  rdx, [ds_playcursor]
    xor  r8d, r8d
    mov  rax, qword  [rcx]
    call qword  [rax + DSVT_GetCurrentPosition]
    mov  esi, dword  [ds_playcursor]
    shr  esi, FSOUND_Block+2
    and  esi, fragmentsmask
end if
if DRIVER_WINMM
    mov  dword  [mmt], 4; TIME_MS
    mov  rcx, qword  [hWaveOut]
    lea  rdx, [mmt]
    mov  r8d, 12
    call waveOutGetPosition
    mov  esi, dword  [mmt+4]
    shr  esi, FSOUND_Block+2
    and  esi, fragmentsmask
end if
if DRIVER_OPENAL
    mov  ecx, dword  [hWaveOut]
    mov  edx, AL_SOURCE_STATE
    lea  r8, [oal_value]
    call alGetSourcei
    cmp  dword  [oal_value], AL_PLAYING
    je   oal_source_playing
    mov  ecx, dword  [hWaveOut]
    call alSourcePlay
oal_source_playing:
    mov  dword  [oal_value], 0
    mov  ecx, dword  [hWaveOut]
    mov  edx, AL_BUFFERS_PROCESSED
    lea  r8, [oal_value]
    call alGetSourcei
    mov  esi, dword  [oal_value]
end if
thread_loop_2:
    mov  ecx, 5
    call Sleep
    cmp  dword  [SW_Exit], 0
    jne  thread_exit
if DRIVER_OPENAL
    dec  esi
    js   thread_loop_1
    mov  ecx, dword  [hWaveOut]
    mov  edx, 1
    lea  r8, [oal_bufid]
    call alSourceUnqueueBuffers
else
    cmp  dword  [uFMOD_FillBlk], esi
    je   thread_loop_1
end if
if INFO_API_ON
    cmp  byte  [ufmod_pause_], 0
    jne  thread_realblock_ok
    inc  byte  [RealBlock]
    cmp  byte  [RealBlock], totalblocks
    jl   thread_realblock_ok
    mov  byte  [RealBlock], 0
thread_realblock_ok:
end if
    lea  rax, [thread_loop_2]
    push rax
    jmp  uFMOD_SW_Fill; returns to thread_loop_2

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
    lea  rdi, [MixBuf]
    xor  eax, eax
    rep  stosd
    lea  r15, [MixBuf]
    mov  r14, r15
    lea  rsi, [_mod+36]

if PAUSE_RESUME_ON
    cmp  byte  [ufmod_pause_], al
    mov  ebp, eax
    jne  do_swfill
end if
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
    call DoNote; EBX returns pattern pointer
if ROWCOMMANDS_ON
    cmp  dword  [rsi + uF_MOD_nextrow-36], -1
    jne  inc_tick
end if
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
if NOLOOP_ON
    cmp  byte  [ufmod_noloop], al
    je   set_restart
    mov  dword  [SW_Exit], 1
    ; stop the output device so the last buffer does not loop forever
if DRIVER_WINMM
    mov  rcx, qword  [hWaveOut]
    call waveOutReset
end if
if DRIVER_DIRECTSOUND
    mov  rcx, qword  [hWaveOut]
    mov  rax, qword  [rcx]
    call qword  [rax + DSVT_Stop]
end if
    jmp  inc_tick
set_restart:
end if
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
if PATTERNDELAY_ON
    add  eax, dword  [rsi + uF_MOD_patterndelay-36]
end if
    cmp  dword  [rsi + uF_MOD_tick-36], eax
    jl   mixedleft_nz
if PATTERNDELAY_ON
    and  dword  [rsi + uF_MOD_patterndelay-36], 0
end if
    and  dword  [rsi + uF_MOD_tick-36], 0
mixedleft_nz:
    mov  edi, ebp
    cmp  ebx, edi
    jae  fill_ramp
    mov  edi, ebx
fill_ramp:
    sub  ebp, edi
    lea  r8, [r14 + rdi*8]; tail for Ramp
    mov  rdx, r14
    call Ramp; preserves R14 and RDI
    lea  r14, [r14 + rdi*8]; advance to tail
if INFO_API_ON
    lea  eax, [rdi+rdi*4]
    cdq
    shl  eax, 2
    mov  ecx, FSOUND_MixRate/50
    div  ecx
    add  dword  [time_ms], eax
end if
    sub  ebx, edi
    test ebp, ebp
    jnz  fill_loop_1
    mov  dword  [rsi + uF_MOD_mixer_samplesleft-36], ebx
if INFO_API_ON
    mov  eax, dword  [uFMOD_FillBlk]
    lea  r10, [tInfo]
    lea  rdx, [r10 + rax*8 + 4]
    mov  ecx, dword  [rsi + uF_MOD_row-36]
    or   ecx, dword  [rsi + uF_MOD_order-2-36]
    mov  dword  [rdx], ecx
end if

do_swfill:
    mov  rsi, r15
    xor  ebx, ebx
    xor  ebp, ebp
if DRIVER_DIRECTSOUND
    ; Lock the output buffer
    mov  eax, dword  [uFMOD_FillBlk]
    shl  eax, FSOUND_Block+2
    mov  dword  [ds_bytes1], 0
    mov  rcx, qword  [hWaveOut]
    mov  edx, eax
    mov  r8d, FSOUND_BlockSize*4
    lea  r9, [ds_ptr1]
    lea  r10, [ds_bytes1]
    mov  qword  [rsp+32], r10
    mov  qword  [rsp+40], 0
    mov  qword  [rsp+48], 0
    mov  qword  [rsp+56], 0
    mov  rax, qword  [rcx]
    call qword  [rax + DSVT_Lock]
    test eax, eax
    jns  DS_lock_ok
    cmp  eax, DSERR_BUFFERLOST
    jne  DS_R
    mov  rcx, qword  [hWaveOut]
    mov  rax, qword  [rcx]
    call qword  [rax + DSVT_Restore]
    jmp  DS_R
DS_lock_ok:
    mov  ecx, dword  [ds_bytes1]
    mov  rdi, qword  [ds_ptr1]
    shr  ecx, 1
    jz   SW_Fill_Ret
end if
if DRIVER_WINMM
    mov  eax, dword  [uFMOD_FillBlk]
    shl  eax, FSOUND_Block+2
    lea  rdi, [databuf]
    add  rdi, rax
    mov  ecx, FSOUND_BlockSize*2
end if
if DRIVER_OPENAL
    mov  rdi, r15; clip straight into MixBuf
    mov  ecx, FSOUND_BlockSize*2
end if

fill_loop_2:
    lodsd
if INFO_API_ON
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
if VOL_CONTROL_ON
    mul  dword  [ufmod_vol]
    shr  eax, 15
end if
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
else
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
if VOL_CONTROL_ON
    mul  dword  [ufmod_vol]
    shr  eax, 15
end if
    xor  eax, ebx
    sub  eax, ebx
end if
    dec  ecx
    stosw
    jnz  fill_loop_2

SW_Fill_Ret:
if DRIVER_DIRECTSOUND
    mov  rcx, qword  [hWaveOut]
    mov  rdx, qword  [ds_ptr1]
    mov  r8d, dword  [ds_bytes1]
    xor  r9d, r9d
    mov  qword  [rsp+32], 0
    mov  rax, qword  [rcx]
    call qword  [rax + DSVT_Unlock]
DS_R:
end if
if DRIVER_OPENAL
    ; upload the mixed block and queue it on the source
    mov  ecx, dword  [oal_bufid]
    mov  edx, AL_FORMAT_STEREO16
    lea  r8, [MixBuf]
    mov  r9d, FSOUND_BlockSize*4
    mov  dword  [rsp+32], FSOUND_MixRate
    call alBufferData
    mov  ecx, dword  [hWaveOut]
    mov  edx, 1
    lea  r8, [oal_bufid]
    call alSourceQueueBuffers
end if
    mov  eax, dword  [uFMOD_FillBlk]
    inc  eax
    cmp  eax, totalblocks
    jl   sw_store_blk
    xor  eax, eax
sw_store_blk:
    mov  dword  [uFMOD_FillBlk], eax
if INFO_API_ON
    shr  ebp, FSOUND_Block
    shl  ebx, 16-FSOUND_Block
    mov  bx, bp
    lea  r10, [tInfo]
    mov  dword  [r10 + rax*8], ebx
end if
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
if JUMP_TO_PAT_ON
public uFMOD_Jump2Pattern
uFMOD_Jump2Pattern:
    lea  r10, [_mod]
    movzx eax, cx
    and  dword  [r10 + uF_MOD_nextrow], 0
    cmp  ax, word  [r10 + uF_MOD_numorders]
    sbb  edx, edx
    and  eax, edx
    mov  dword  [r10 + uF_MOD_nextorder], eax
    ret
end if

if VOL_CONTROL_ON
public uFMOD_SetVolume
uFMOD_SetVolume:
    cmp  ecx, 25
    jbe  setvol_ok
    mov  ecx, 25
setvol_ok:
    lea  r10, [vol_scale]
    movzx eax, word  [r10 + rcx*2]
    mov  dword  [ufmod_vol], eax
    ret
end if

if PAUSE_RESUME_ON
public uFMOD_Pause
uFMOD_Pause:
    mov  byte  [ufmod_pause_], 1
    ret

public uFMOD_Resume
uFMOD_Resume:
    mov  byte  [ufmod_pause_], 0
    ret
end if

if INFO_API_ON
public uFMOD_GetStats
uFMOD_GetStats:
    mov  ecx, 8
    jmp  get_stats_common

public uFMOD_GetRowOrder
uFMOD_GetRowOrder:
    mov  ecx, 12
get_stats_common:
    lea  r10, [RealBlock]
    mov  eax, dword  [r10]
    add  r10, rcx
    mov  eax, dword  [r10 + rax*8]
    ret

public uFMOD_GetTime
uFMOD_GetTime:
    mov  eax, dword  [time_ms]
    ret

public uFMOD_GetTitle
uFMOD_GetTitle:
    lea  rax, [szTtl]
    ret
end if

; -------------------------------------------------------------- DllMain
public DllEntry
DllEntry:
    cmp  edx, 0; DLL_PROCESS_DETACH
    jne  dll_entry_ok
    sub  rsp, 40
    call uFMOD_FreeSong
    add  rsp, 40
dll_entry_ok:
    mov  eax, 1
    ret
