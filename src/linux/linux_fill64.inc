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
    call DoNote
    cmp  dword ptr [rsi + uF_MOD_nextrow-36], -1
    jne  inc_tick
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
    cmp  byte ptr [ufmod_noloop], al
    je   set_restart
    mov  dword ptr [SW_Exit], 1
    jmp  inc_tick
set_restart:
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
    lea  r8, [r14 + rdi*8]
    mov  rdx, r14
    call Ramp
    lea  r14, [r14 + rdi*8]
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
    lea  r10, [tInfo]
    lea  rdx, [r10 + rax*8 + 4]
    mov  ecx, dword ptr [rsi + uF_MOD_row-36]
    or   ecx, dword ptr [rsi + uF_MOD_order-2-36]
    mov  dword ptr [rdx], ecx
ENDIF

do_swfill:
    mov  rsi, r15
    xor  ebx, ebx
    xor  ebp, ebp
    mov  rdi, r15
    mov  ecx, FSOUND_BlockSize*2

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
IF DRIVER_OSS
    lea  rsi, [MixBuf]
    mov  edi, dword ptr [oss_fd]
    mov  edx, FSOUND_BlockSize*4
    mov  eax, SYS_write
    syscall
ENDIF
IF DRIVER_ALSA
    mov  rdi, qword ptr [hPCM]
    lea  rsi, [MixBuf]
    mov  edx, FSOUND_BlockSize
    call snd_pcm_writei
    test eax, eax
    jns  alsa_write_ok
    mov  rdi, qword ptr [hPCM]
    call snd_pcm_prepare
alsa_write_ok:
ENDIF
IF DRIVER_OPENAL
    mov  edi, dword ptr [oal_bufid]
    mov  esi, AL_FORMAT_STEREO16
    lea  rdx, [MixBuf]
    mov  ecx, FSOUND_BlockSize*4
    mov  r8d, FSOUND_MixRate
    call alBufferData
    mov  edi, dword ptr [oal_source]
    mov  esi, 1
    lea  rdx, [oal_bufid]
    call alSourceQueueBuffers
ENDIF

    mov  eax, dword ptr [uFMOD_FillBlk]
    inc  eax
IF DRIVER_OSS
    cmp  eax, dword ptr [oss_numblocks]
ELSE
    cmp  eax, totalblocks
ENDIF
    jl   sw_store_blk
    xor  eax, eax
sw_store_blk:
    mov  dword ptr [uFMOD_FillBlk], eax
IF INFO_API_ON
    shr  ebp, FSOUND_Block
    shl  ebx, 16-FSOUND_Block
    mov  bx, bp
    lea  r10, [tInfo]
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
