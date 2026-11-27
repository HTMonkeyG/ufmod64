; CORE_LOADER64.INC
; -----------------
; uFMOD x64 port: XM loader.
;
; Internal fread callback convention (from the original code):
;   RAX = destination buffer
;   EDX = number of bytes
;   call qword ptr [uFMOD_fread]
; The loader's open callback is called with RSI = lpXM.

LoadXM:
; RSI = lpXM on entry (filename / memory pointer / resource name)
loadxm_count1       EQU -8
loadxm_numpat       EQU -12
loadxm_count2       EQU -16
loadxm_fnumpat_cnt  EQU -20
loadxm_skip         EQU -24
loadxm_pat          EQU -40
loadxm_pat_size     EQU -35    ; dword at pat+5 (rows | packedsize<<16)
loadxm_fnumpat      EQU -48
loadxm_sample_2     EQU -96
loadxm_s0loopmode   EQU -78    ; sample_2 + 18
loadxm_s0bytes      EQU -82    ; sample_2 + 14
loadxm_s0looplen    EQU -88    ; sample_2 + 8
loadxm_s0loopstart  EQU -92    ; sample_2 + 4
loadxm_tmp          EQU -136
loadxm_tmp27        EQU -109   ; tmp + 27
loadxm_tmp29        EQU -107   ; tmp + 29

    push rbx
    push rsi
    push rdi
    push rbp
    mov  rbp, rsp
    sub  rsp, 152

    ; *** OPEN THE INPUT
    mov  rax, qword ptr [uFMOD_fopen]
    call rax

    ; *** READ THE XM HEADER (336 bytes) STRAIGHT INTO _mod
    lea  rsi, _mod
    mov  rax, rsi
    mov  edx, uF_MOD_size
    call qword ptr [uFMOD_fread]

    xor  ecx, ecx
    mov  eax, dword ptr [rsi + uF_MOD_mixer_samplespertick] ; header size
    lea  eax, [rax+60]
    mov  dword ptr [rbp + loadxm_count1], 0
    call uFMOD_lseek                 ; pos=EAX, org=0
    xor  eax, eax

IF INFO_API_ON
    ; *** SAVE TRACK TITLE (ANSI)
    lea  rdx, [rsi+17]
    lea  rdi, szTtl
    mov  ecx, 20
loadxm_ttl:
    mov  al, byte ptr [rdx]
    inc  rdx
    cmp  al, 20h
    jl   loadxm_ttl_ok
    stosb
loadxm_ttl_ok:
    dec  ecx
    jnz  loadxm_ttl
    xor  eax, eax
    stosd                            ; null-terminate
ELSE
    xor  eax, eax
ENDIF

    ; *** COUNT THE NUMBER OF PATTERNS
    movzx ecx, word ptr [rsi + uF_MOD_numorders]
    movzx ebx, word ptr [rsi + uF_MOD_numpatternsmem]
    neg  ebx
    mov  rdi, rsi
    sbb  edx, edx
    and  ecx, edx
    neg  ebx
    dec  ecx
    movzx edx, dl
    mov  dword ptr [rbp + loadxm_fnumpat_cnt], ebx
IF CHK4VALIDITY
    cmp  ecx, edx
    ja   loadxm_fail
ENDIF
loadxm_for_pats:
    mov  dl, byte ptr [rsi + uF_MOD_orderlist]
    cmp  edx, eax
    jbe  loadxm_for_continue
    xchg eax, edx
loadxm_for_continue:
    inc  rsi
    dec  ecx
    jns  loadxm_for_pats
    mov  dword ptr [rbp + loadxm_numpat], eax
    inc  eax
    mov  rsi, rdi
    movzx edx, word ptr [rsi + uF_MOD_numorders]

    ; *** ALLOCATE PATTERN ARRAY & CHANNEL POOLS
    mov  ebx, dword ptr [rbp + loadxm_fnumpat_cnt]
    cmp  eax, ebx
    jae  loadxm_pats_ok2
    xchg eax, ebx
loadxm_pats_ok2:
    movzx ecx, byte ptr [rsi + uF_MOD_numinsts]
    imul ecx, uF_INST_size
    mov  word ptr [rsi + uF_MOD_numpatternsmem], ax
    mov  edx, eax
    imul edx, uF_PAT_size
    lea  edi, [rcx + rdx]
    mov  eax, edi
    sub  edi, ecx                    ; edi = pattern array bytes
    movzx ecx, byte ptr [rsi + uF_MOD_numchannels_xm]
IF CHK4VALIDITY
    cmp  ecx, 64
    jle  loadxm_numchan_ok
    xor  ecx, ecx
loadxm_numchan_ok:
ENDIF
    mov  dword ptr [rsi + uF_MOD_numchannels], ecx
    imul ebx, ecx, FSOUND_CHANNEL_size*2
IF CHK4VALIDITY
    test ebx, ebx
    jz   loadxm_fail
ENDIF
    mov  dword ptr [rbp + loadxm_count2], ecx
    imul edx, ecx, uF_CHAN_size
    add  edx, ebx
    add  eax, edx
    call alloc
    test rax, rax
    jz   loadxm_fail
    lea  rdx, [rax + rbx]            ; uFMOD_Ch pool base
    mov  qword ptr [rsi + uF_MOD_Channels], rax
    mov  qword ptr [rsi + uF_MOD_uFMOD_Ch], rdx
loop_2:
    mov  byte ptr [rax + FSOUND_CHANNEL_speedhi], 1
    mov  qword ptr [rdx + uF_CHAN_cptr], rax
    add  rax, FSOUND_CHANNEL_size*2
    add  rdx, uF_CHAN_size
    dec  dword ptr [rbp + loadxm_count2]
    jnz  loop_2
    mov  qword ptr [rsi + uF_MOD_pattern], rdx
    add  rdi, rdx
    movzx ecx, word ptr [rsi + uF_MOD_defaultbpm]
    mov  qword ptr [rsi + uF_MOD_instrument], rdi
    mov  rdi, rdx                    ; pattern array base
    call SetBPM
    mov  eax, dword ptr [rsi + uF_MOD_numchannels]
    movzx ecx, word ptr [rsi + uF_MOD_defaultspeed]
IF GLOBALVOL_ON
    mov  dword ptr [rsi + uF_MOD_globalvolume], 64
ENDIF
    mov  dword ptr [rsi + uF_MOD_speed], ecx
    mov  eax, dword ptr [rbp + loadxm_fnumpat_cnt]

    ; *** READ & UNPACK PATTERNS
loadxm_load_pats:
    lea  rax, [rbp + loadxm_pat]
    mov  edx, 9
    call qword ptr [uFMOD_fread]
    mov  eax, dword ptr [rbp + loadxm_pat_size]
    mov  ecx, dword ptr [rsi + uF_MOD_numchannels]
    cmp  eax, 10000h
    mov  dword ptr [rdi], eax
    movzx eax, ax
    jb   loadxm_ldpats_continue      ; skip an empty pattern
IF CHK4VALIDITY
    cmp  eax, 257
    sbb  edx, edx
    and  eax, edx
    jz   loadxm_fail
ENDIF
    mul  ecx
    mov  dword ptr [rbp + loadxm_count2], eax
    lea  eax, [rax+rax*4]            ; x SIZE FMUSIC_NOTE
    call alloc
    test rax, rax
    jz   loadxm_fail
    mov  qword ptr [rdi + uF_PAT_data], rax
    mov  rbx, rax

loadxm_for_rowsxchan:
    push rsi
    mov  rsi, qword ptr [uFMOD_fread]
    xor  edx, edx
    lea  rax, [rbp + loadxm_skip]
    inc  edx
    call rsi
    movzx edx, byte ptr [rbp + loadxm_skip]
    test dl, 80h
    jz   loadxm_noskip
    and  edx, 1
    jz   loadxm_nonote
    mov  rax, rbx
    call rsi
loadxm_nonote:
    test byte ptr [rbp + loadxm_skip], 2
    jz   loadxm_nonumber
    xor  edx, edx
    lea  rax, [rbx+1]
    inc  edx
    call rsi
loadxm_nonumber:
    test byte ptr [rbp + loadxm_skip], 4
    jz   loadxm_novolume
    xor  edx, edx
    lea  rax, [rbx+2]
    inc  edx
    call rsi
loadxm_novolume:
    test byte ptr [rbp + loadxm_skip], 8
    jz   loadxm_noeffect
    xor  edx, edx
    lea  rax, [rbx+3]
    inc  edx
    call rsi
loadxm_noeffect:
    test byte ptr [rbp + loadxm_skip], 16
    jz   loadxm_isnote97
    xor  edx, edx
    lea  rax, [rbx+4]
    inc  edx
    jmp  loadxm_skip_read
loadxm_noskip:
    test edx, edx
    jz   loadxm_skip_z
    mov  byte ptr [rbx], dl
loadxm_skip_z:
    lea  rax, [rbx+1]
    mov  dl, 4
loadxm_skip_read:
    call rsi
loadxm_isnote97:
    pop  rsi
    inc  rbx
    mov  dl, byte ptr [rsi + uF_MOD_numinsts]
    cmp  byte ptr [rbx], dl
    jbe  loadxm_number_ok
    mov  byte ptr [rbx], 0
loadxm_number_ok:
    add  rbx, 4
    dec  dword ptr [rbp + loadxm_count2]
    jnz  loadxm_for_rowsxchan

loadxm_ldpats_continue:
    inc  dword ptr [rbp + loadxm_count1]
    mov  eax, dword ptr [rbp + loadxm_count1]
    mov  eax, dword ptr [rbp + loadxm_fnumpat_cnt]
    add  rdi, uF_PAT_size
    cmp  eax, dword ptr [rbp + loadxm_count1]
    ja   loadxm_load_pats

    ; allocate and clear any extra patterns
    mov  ecx, dword ptr [rbp + loadxm_numpat]
    cmp  ecx, eax
    jb   loadxm_extrapats_ok
    mov  rbx, qword ptr [rsi + uF_MOD_pattern]
    mov  eax, dword ptr [rsi + uF_MOD_numchannels]
    push rsi
    mov  edx, ecx
    imul edx, uF_PAT_size
    lea  rsi, [rbx + rdx]
    lea  edi, [eax+eax*4]
    shl  edi, 6                      ; numchannels*64*SIZE FMUSIC_NOTE
loadxm_for_extrapats:
    dec  dword ptr [rbp + loadxm_numpat]
    mov  eax, edi
    mov  byte ptr [rsi], 64
    call alloc
    test rax, rax
    jz   loadxm_fail
    mov  qword ptr [rsi + uF_PAT_data], rax
    sub  rsi, uF_PAT_size
    mov  eax, dword ptr [rbp + loadxm_fnumpat_cnt]
    cmp  dword ptr [rbp + loadxm_numpat], eax
    jae  loadxm_for_extrapats
    pop  rsi
loadxm_extrapats_ok:
    xor  eax, eax
    mov  dword ptr [rsi + uF_MOD_mixer_samplesleft], eax
    mov  dword ptr [rsi + uF_MOD_tick], eax
IF PATTERNDELAY_ON
    lea  rdi, [rsi + uF_MOD_patterndelay]
    stosd
ELSE
    lea  rdi, [rsi + uF_MOD_nextorder]
ENDIF
    stosd
    stosd

    ; *** LOAD INSTRUMENTS
    mov  al, byte ptr [rsi + uF_MOD_numinsts]
    test al, al
    jz   loadxm_ret1
    mov  byte ptr [rbp + loadxm_count1], al
    mov  rbx, qword ptr [rsi + uF_MOD_instrument]

loadxm_for_instrs:
    lea  rax, [rbp + loadxm_tmp]
    mov  edx, 33
    call qword ptr [uFMOD_fread]
    mov  esi, dword ptr [rbp + loadxm_tmp] ; first sample offset
    mov  dl, byte ptr [rbp + loadxm_tmp27]
    movzx eax, dl
    sub  esi, 33
    test dl, dl
    jz   loadxm_inst_ok
IF CHK4VALIDITY
    xor  eax, eax
    cmp  dword ptr [rbp + loadxm_tmp29], 41
    sbb  ecx, ecx
    not  ecx
    or   edx, ecx
    cmp  dl, 16
    ja   loadxm_fail
ENDIF
    mov  edx, 208
    lea  rax, [rbx + uF_INST_keymap]
    sub  esi, edx
    call qword ptr [uFMOD_fread]
loadxm_inst_ok:
    xor  ecx, ecx
    xchg eax, esi
    inc  ecx
    call uFMOD_lseek

    lea  rdx, [rbx + uF_INST_VOLfade]
    xor  eax, eax
    mov  cx, word ptr [rdx]
    shl  ecx, 1
    cmp  byte ptr [rdx + uF_INST_VOLnumpoints - uF_INST_VOLfade], 2
    mov  word ptr [rdx], cx
    jnb  ladxm_voltype_ok
    mov  byte ptr [rdx + uF_INST_VOLtype - uF_INST_VOLfade], al
ladxm_voltype_ok:
    cmp  byte ptr [rdx + uF_INST_PANnumpoints - uF_INST_VOLfade], 2
    jnb  loadxm_PANtype_ok
    mov  byte ptr [rdx + uF_INST_PANtype - uF_INST_VOLfade], al
loadxm_PANtype_ok:
    cmp  byte ptr [rbp + loadxm_tmp27], al
    je   loadx_for_loadsamp_end
    mov  dword ptr [rbp + loadxm_numpat], eax   ; sample index = 0
    mov  qword ptr [rbp + loadxm_fnumpat], rbx  ; sample pointer array

loadxm_for_samp:
    lea  rax, [rbp + loadxm_sample_2]
    mov  edx, dword ptr [rbp + loadxm_tmp29]
    cmp  edx, 40                     ; the buffer holds the 40-byte XM sample header
    jbe  loadxm_ssh_ok
    mov  edx, 40
loadxm_ssh_ok:
    call qword ptr [uFMOD_fread]
    mov  esi, dword ptr [rbp + loadxm_s0loopstart]
    mov  edi, dword ptr [rbp + loadxm_s0looplen]
    mov  al, byte ptr [rbp + loadxm_s0bytes]
    mov  ecx, eax
    shr  eax, 4
    and  al, 1
    mov  byte ptr [rbp + loadxm_s0bytes], al
    jz   loadxm_s0bytes_ok
    shr  dword ptr [rbp + loadxm_sample_2], 1
    shr  esi, 1
    shr  edi, 1
loadxm_s0bytes_ok:
    mov  eax, dword ptr [rbp + loadxm_sample_2]
    cmp  eax, esi
    jg   loadxm_loopstart_ok
    mov  esi, eax
loadxm_loopstart_ok:
    lea  edx, [rsi+rdi]
    sub  edx, eax
    js   loadxm_looplen_ok
    sub  edi, edx
loadxm_looplen_ok:
    and  ecx, 3
    jz   loadxm_reset_sample
    test edi, edi
    jnz  loadxm_s0loop_ok
loadxm_reset_sample:
    xor  esi, esi
    xor  ecx, ecx
    mov  edi, eax
loadxm_s0loop_ok:
    mov  dword ptr [rbp + loadxm_s0loopstart], esi
    mov  dword ptr [rbp + loadxm_s0looplen], edi
    mov  byte ptr [rbp + loadxm_s0loopmode], cl
    lea  eax, [rax+rax+32]           ; length*2 + sizeof(FSOUND_SAMPLE)
    call alloc
    test rax, rax
    jz   loadxm_fail
    mov  rcx, qword ptr [rbp + loadxm_fnumpat]
    mov  qword ptr [rcx], rax
    inc  dword ptr [rbp + loadxm_numpat]
    add  qword ptr [rbp + loadxm_fnumpat], 8
    push 5
    mov  rdi, rax                    ; destination sample struct
    mov  eax, dword ptr [rbp + loadxm_numpat]
    pop  rcx
    cmp  al, byte ptr [rbp + loadxm_tmp27]
    lea  rsi, [rbp + loadxm_sample_2]
    rep  movsd
    jb   loadxm_for_samp

    ; *** LOAD SAMPLE DATA
    mov  dword ptr [rbp + loadxm_numpat], ecx   ; zero the sample index
loadx_for_loadsamp:
    mov  rsi, qword ptr [rbx + rcx*8]
    xor  eax, eax
    mov  edx, dword ptr [rsi]
    mov  ch, byte ptr [rsi + uF_SAMP_Resved]
    mov  cl, byte ptr [rsi + uF_SAMP_bytes]
IF CHK4VALIDITY
    test edx, 0FFC00000h
    jnz  loadxm_fail
ENDIF
    add  rsi, uF_SAMP_buff
IF ADPCM_ON
    cmp  ch, 0ADh
    jne  loadxm_regular_samp
    inc  edx
    mov  rdi, rsi
    sar  edx, 1
    push rbx
    push rdx
    lea  edx, [rdx+rdx*2]
    add  rdi, rdx
    lea  edx, [rax+16]
    lea  rax, [rbp + loadxm_sample_2]
    mov  rbx, rax
    call qword ptr [uFMOD_fread]     ; compression table
    pop  rdx
    mov  rax, rdi
    call qword ptr [uFMOD_fread]     ; compressed data
    mov  rdx, rsi
    xor  ecx, ecx
loadxm_unpack_loop:
    cmp  rdx, rdi
    jge  loadxm_unpack_ok
    mov  al, byte ptr [rdi]
    mov  ah, al
    and  al, 0Fh
    xlatb
    shr  ah, 4
    inc  rdi
    add  ch, al
    mov  al, ah
    xlatb
    add  al, ch
    shl  eax, 24
    or   ecx, eax
    mov  dword ptr [rdx], ecx
    shr  ecx, 16
    add  rdx, 4
    jmp  loadxm_unpack_loop
loadxm_unpack_ok:
    pop  rbx
    jmp  loadxm_chk_loop_bidi
loadxm_regular_samp:
ENDIF
    shl  edx, cl
    mov  rax, rsi
    call qword ptr [uFMOD_fread]
    mov  ecx, dword ptr [rsi + uF_SAMP__length - uF_SAMP_buff]
    lea  rdi, [rcx+rsi]
    lea  rax, [rdi+rcx]
    xor  edx, edx
    cmp  byte ptr [rsi + uF_SAMP_bytes - uF_SAMP_buff], dl
    jne  loadxm_16bit_ok
    ; promote 8-bit samples to 16-bit
loadxm_to16bits:
    dec  rax
    dec  rdi
    dec  rax
    mov  dh, byte ptr [rdi]
    cmp  rax, rdi
    mov  word ptr [rax], dx
    ja   loadxm_to16bits
    xor  edx, edx
loadxm_16bit_ok:
    mov  rax, rsi
loadxm_do_delta_conv:
    add  dx, word ptr [rax]
    mov  word ptr [rax], dx
    dec  ecx
    lea  rax, [rax+2]
    jg   loadxm_do_delta_conv
    js   loadxm_loops_ok
loadxm_chk_loop_bidi:
    mov  eax, dword ptr [rsi + uF_SAMP_looplen - uF_SAMP_buff]
    mov  ecx, dword ptr [rsi + uF_SAMP_loopstart - uF_SAMP_buff]
    add  eax, ecx
    cmp  byte ptr [rsi + uF_SAMP_loopmode - uF_SAMP_buff], 2
    lea  rax, [rsi + rax*2]
    jnz  loadxm_chk_loop_normal
    mov  cx, word ptr [rax-2]
    jmp  loadxm_fix_loop
loadxm_chk_loop_normal:
    cmp  byte ptr [rsi + uF_SAMP_loopmode - uF_SAMP_buff], 1
    jnz  loadxm_loops_ok
    mov  cx, word ptr [rsi + rcx*2]
loadxm_fix_loop:
    mov  word ptr [rax], cx
loadxm_loops_ok:
    inc  dword ptr [rbp + loadxm_numpat]
    mov  ecx, dword ptr [rbp + loadxm_numpat]
    cmp  cl, byte ptr [rbp + loadxm_tmp27]
    jb   loadx_for_loadsamp

loadx_for_loadsamp_end:
    add  rbx, uF_INST_size
    dec  byte ptr [rbp + loadxm_count1]
    jnz  loadxm_for_instrs

loadxm_ret1:
    mov  eax, 1
    jmp  loadxm_R
loadxm_fail:
    xor  eax, eax
loadxm_R:
    leave
    pop  rdi
    pop  rsi
    pop  rbx
    ret
