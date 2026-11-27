; ------------------------------------------------------------------
; Generated from src/core_mixer64.inc by tools/masm2nasm.py (nasm) -- do not edit.
; ------------------------------------------------------------------
; CORE_MIXER64.INC
; ----------------
; uFMOD x64 port: mixer and per-effect helpers.

; --------------------------------------------------------------- MIXER
; Ramp
;   RSI = &_mod+36
;   EDI = number of output units to mix
;   RDX = mix buffer pointer
;   R8  = tail/end pointer (mix buffer + units*8)
; The mixer writes 32-bit accumulators: L0,R0,L1,R1,... (8 bytes per
; stereo frame).  Clipping happens later in uFMOD_SW_Fill.
Ramp:
    push rbx
    push rbp
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15

    mov  r12, rsi
    mov  r13, rdx; mix buffer start (informational)
    mov  rcx, qword  [r12 + uF_MOD_Channels - 36]

loop_ch:
    mov  r15, qword  [rcx + FSOUND_CHANNEL_fsptr]
    test r15, r15; if(!fsptr) skip this channel
    jz   MixExit_1

    mov  r14, r13; current mix buffer pointer
    mov  r10d, edi; save remaining output length
    mov  ebx, dword  [rcx + FSOUND_CHANNEL_mixpos]

CalculateLoopCount:
    cmp  byte  [rcx + FSOUND_CHANNEL_speeddir], 0
    mov  rsi, r15; sample pointer
    mov  edx, dword  [rsi + uF_SAMP_loopstart]
    mov  eax, dword  [rcx + FSOUND_CHANNEL_mixposlo]
    jne  samplesleftbackwards
    ; samples left from mixpos to loop end
    add  edx, dword  [rsi + uF_SAMP_looplen]
    sub  edx, ebx
    ja   submixpos
    mov  edx, dword  [rsi + uF_SAMP__length]
    sub  edx, ebx
submixpos:
    neg  edx
    neg  eax
    adc  edx, ebx
samplesleftbackwards:
    ; samples left from mixpos to loop start
    neg  edx
    add  edx, ebx
    js   MixExit
    ; edx:eax = number of samples left to mix (<<5 fixed point)
    mov  ebp, dword  [rcx + FSOUND_CHANNEL_speedlo]
    shrd eax, edx, 5
    mov  ebx, dword  [rcx + FSOUND_CHANNEL_speedhi]
    shr  edx, 5
    shrd ebp, ebx, 5
    jnz  speedok
    mov  ebp, FREQ_40HZ_p
    mov  dword  [rcx + FSOUND_CHANNEL_speedlo], FREQ_40HZ_f
speedok:
    div  ebp
    xor  ebp, ebp
    neg  edx
    adc  eax, ebp
    jz   DoOutputbuffEnd
    cmp  eax, edi
    ; flag whether the output buffer end is reached first
    seta byte  [mix_endflag]
    jae  staywithoutputbuffend
    xchg eax, edi
staywithoutputbuffend:
%if RAMP_NONE
%else
    movzx eax, word  [rcx + FSOUND_CHANNEL_ramp_count]
%endif
    mov  edx, dword  [rcx + FSOUND_CHANNEL_leftvolume]
    mov  ebp, dword  [rcx + FSOUND_CHANNEL_rightvolume]
%if RAMP_NONE
    mov  dword  [rcx + FSOUND_CHANNEL_ramp_leftvolume], edx
    mov  dword  [rcx + FSOUND_CHANNEL_ramp_rightvolume], ebp
%else
    shl  ebp, 16
    or   ebp, edx
    test eax, eax
    mov  dword  [mix_count_before], edi
    jz   volumerampstart
    cmp  ebp, dword  [rcx + FSOUND_CHANNEL_ramp_LR_target]
    je   volumerampclamp
volumerampstart:
    mov  dword  [rcx + FSOUND_CHANNEL_ramp_LR_target], ebp
    shl  edx, volumeramps_pow
    xor  bp, bp
    sub  edx, dword  [rcx + FSOUND_CHANNEL_ramp_leftvolume]
    xor  eax, eax
    sar  edx, volumeramps_pow
    mov  dword  [rcx + FSOUND_CHANNEL_ramp_leftspeed], edx
    jz   novolumerampL
    mov  al, volumerampsteps
novolumerampL:
    shr  ebp, 16-volumeramps_pow
    sub  ebp, dword  [rcx + FSOUND_CHANNEL_ramp_rightvolume]
    sar  ebp, volumeramps_pow
    mov  dword  [rcx + FSOUND_CHANNEL_ramp_rightspeed], ebp
    jz   novolumerampR
    mov  al, volumerampsteps
novolumerampR:
    test eax, eax
    mov  word  [rcx + FSOUND_CHANNEL_ramp_count], ax
    jz   volumerampend
volumerampclamp:
    cmp  edi, eax
    jbe  volumerampend
    mov  edi, eax
volumerampend:
    mov  eax, dword  [rcx + FSOUND_CHANNEL_ramp_leftspeed]
    mov  dword  [mix_ramp_left], eax
    mov  eax, dword  [rcx + FSOUND_CHANNEL_ramp_rightspeed]
    mov  dword  [mix_ramp_right], eax
%endif
    mov  dword  [mix_count], edi

    ; set up inner loop registers
    mov  ebx, dword  [rcx + FSOUND_CHANNEL_mixpos]
    lea  rbx, [rsi + rbx*2 + uF_SAMP_buff]
    cmp  byte  [rcx + FSOUND_CHANNEL_speeddir], 0
    mov  rsi, r14; current mix buffer
    mov  edx, dword  [rcx + FSOUND_CHANNEL_speedhi]
    mov  ebp, dword  [rcx + FSOUND_CHANNEL_speedlo]
    je   MixLoop16
    ; neg edx:ebp
    neg  ebp
    not  edx
    sbb  edx, -1
    align 4
MixLoop16:
    push rdi
    push rdx
    movsx edi, word  [rbx]
    movsx eax, word  [rbx+2]
    mov  edx, dword  [rcx + FSOUND_CHANNEL_mixposlo]
    sub  eax, edi
    shr  edx, 1
    imul edx
    shl  edi, volumeramps_pow-1
    shld edx, eax, volumeramps_pow
    add  edx, edi
%if RAMP_NONE
    mov  eax, edx
    imul edx, dword  [rcx + FSOUND_CHANNEL_ramp_rightvolume]
    add  dword  [rsi], edx
    imul dword  [rcx + FSOUND_CHANNEL_ramp_leftvolume]
    add  dword  [rsi+4], eax
%else
    xchg eax, edx
    mov  edi, eax
    imul dword  [rcx + FSOUND_CHANNEL_ramp_rightvolume]
    shrd eax, edx, volumeramps_pow-1
    rol  edx, 1
    and  edx, 1
    add  eax, edx
    sar  eax, 1
    add  dword  [rsi], eax
    xchg eax, edi
    imul dword  [rcx + FSOUND_CHANNEL_ramp_leftvolume]
    shrd eax, edx, volumeramps_pow-1
    rol  edx, 1
    and  edx, 1
    add  eax, edx
    mov  edi, dword  [mix_ramp_right]
    sar  eax, 1
    add  dword  [rsi+4], eax
    mov  edx, dword  [mix_ramp_left]
    add  dword  [rcx + FSOUND_CHANNEL_ramp_rightvolume], edi
    add  dword  [rcx + FSOUND_CHANNEL_ramp_leftvolume], edx
%endif
    pop  rdx
    xor  eax, eax
    add  dword  [rcx + FSOUND_CHANNEL_mixposlo], ebp
    pop  rdi
    adc  eax, edx
    add  rsi, 8
    dec  edi
    lea  rbx, [rbx + rax*2]
    jnz  MixLoop16

    ; output buffer accounting
    mov  rax, r8
    sub  rax, rsi
    shr  rax, 3
    mov  edi, eax; output units remaining
    mov  r14, rsi; update current mix buffer
    mov  rsi, r15; sample pointer
    lea  rax, [rsi + uF_SAMP_buff]
    sub  rbx, rax
    shr  rbx, 1
    mov  dword  [rcx + FSOUND_CHANNEL_mixpos], ebx

%if RAMP_NONE
    xor  edx, edx
%else
    ; did a volume ramp just finish?
    movzx edx, word  [rcx + FSOUND_CHANNEL_ramp_count]
    test edx, edx
    jz   DoOutputbuffEnd
    mov  eax, dword  [mix_count]
    cdq
    sub  word  [rcx + FSOUND_CHANNEL_ramp_count], ax
    jnz  DoOutputbuffEnd
    sub  eax, dword  [mix_count_before]
    mov  dword  [rcx + FSOUND_CHANNEL_ramp_leftspeed], edx
    neg  eax
    mov  dword  [rcx + FSOUND_CHANNEL_ramp_rightspeed], edx
    sbb  edx, edx
    test edi, edx
    jnz  CalculateLoopCount
    xor  edx, edx
%endif

DoOutputbuffEnd:
    cmp  byte  [mix_endflag], dl
    jne  MixExit
    movzx eax, byte  [rsi + uF_SAMP_loopmode]
    dec  eax; FSOUND_LOOP_NORMAL = 1
    jnz  CheckBidiLoop
    mov  eax, dword  [rsi + uF_SAMP_loopstart]
    mov  ebp, dword  [rsi + uF_SAMP_looplen]
    add  eax, ebp
    cmp  ebx, eax
    jbe  rewind_ok
    sub  ebx, eax
    xchg eax, ebx
    div  ebp
rewind_ok:
    sub  ebp, edx
    sub  ebx, ebp
    sbb  edx, edx
    not  edx
    and  ebx, edx
    jmp  ChkLoop_OK

CheckBidiLoop:
    dec  eax; FSOUND_LOOP_BIDI = 2
    neg  eax
    adc  edx, -1
    movsxd rdx, edx; 0 or -1 as a 64-bit mask
    and  dword  [rcx + FSOUND_CHANNEL_mixposlo], edx
    and  dword  [rcx + FSOUND_CHANNEL_mixpos], edx
    and  qword  [rcx + FSOUND_CHANNEL_fsptr], rdx
    jz   MixExit
    cmp  byte  [rcx + FSOUND_CHANNEL_speeddir], al
    je   BidiForward
BidiBackwards:
    mov  eax, dword  [rsi + uF_SAMP_loopstart]
    neg  ebp
    dec  eax
    sub  ebp, 1
    dec  byte  [rcx + FSOUND_CHANNEL_speeddir]
    sbb  eax, ebx
    mov  ebx, dword  [rsi + uF_SAMP_loopstart]
    add  ebx, eax
    cmp  eax, dword  [rsi + uF_SAMP_looplen]
    jl   BidiFinish
BidiForward:
    mov  eax, dword  [rsi + uF_SAMP_loopstart]
    add  eax, dword  [rsi + uF_SAMP_looplen]
    lea  edx, [eax-1]
    sbb  eax, ebx
    neg  ebp
    xchg eax, ebx
    sub  ebp, 1
    adc  ebx, edx
    inc  byte  [rcx + FSOUND_CHANNEL_speeddir]
    cmp  ebx, dword  [rsi + uF_SAMP_loopstart]
    jl   BidiBackwards
BidiFinish:
    mov  dword  [rcx + FSOUND_CHANNEL_mixposlo], ebp
ChkLoop_OK:
    test edi, edi
    mov  dword  [rcx + FSOUND_CHANNEL_mixpos], ebx
    jnz  CalculateLoopCount

MixExit:
    mov  edi, r10d; restore remaining output length
MixExit_1:
    mov  rsi, r12
    add  rcx, FSOUND_CHANNEL_size
    cmp  rcx, qword  [r12 + uF_MOD_uFMOD_Ch - 36]
    jl   loop_ch

    pop  r15
    pop  r14
    pop  r13
    pop  r12
    pop  rdi
    pop  rsi
    pop  rbp
    pop  rbx
    ret

; --------------------------------------------------------- AMIGA PERIOD
%if AMIGAPERIODS_ON
AmigaPeriod:
; [sptr] in RCX
; note   in EAX
; ESI != 0
    mov  edx, 132
    push rdi
    sub  edx, eax
    push rsi
    test eax, eax
    push rdx
    movsx eax, byte  [rcx + uF_SAMP_finetune]
    mov  edi, edx
    jz   _do_inc
    cdq
    shl  edx, 1
_do_inc:
    inc  edx
exp2:
    fild dword  [rsp]
    fmul dword  [f0_0833]
    fld  st0
    frndint
    fsub st1, st0
    fxch st1
    f2xm1
    fld1
    faddp st1, st0
    fscale
    fstp st1
    fmul dword  [f13_375]
    fistp dword  [rsp]
    test esi, esi
    pop  rcx
    jz   exp2_end
    sub  edi, edx
    push rdi
    xor  esi, esi
    mov  edi, ecx
    jmp  exp2
exp2_end:
    sub  ecx, edi
    test edx, edx
    jns  _do_imul
    neg  ecx
_do_imul:
    imul ecx
    and  edx, 127
    add  eax, edx
    sar  eax, 7
    pop  rsi
    add  eax, edi
    pop  rdi
    ret
%endif

; ----------------------------------------------------- VIBRATO/TREMOLO
%if VIBRATO_OR_VOLSLIDE
    %if TREMOLO_ON
VibratoOrTremolo:
; cptr+2 = RSI
    movzx ecx, byte  [rsi + uF_CHAN_vibpos-2]
    mov  al, byte  [rsi + uF_CHAN_wavecontrol-2]
    mov  edx, ecx
    add  dl, byte  [rsi + uF_CHAN_vibspeed-2]
    and  edx, 3Fh
    and  eax, 3
    mov  byte  [rsi + uF_CHAN_vibpos-2], dl
    jz   vibrato_c0
    ; C2: square wave
    rol  ecx, 27
    sbb  edx, edx
    xor  edx, 7Fh
    or   edx, 1
    dec  eax
    jnz  vibrato_default
    ; C1: triangle wave
    shr  edx, 24
    ror  ecx, 23
    add  edx, ecx
    neg  edx
    jmp  vibrato_default
vibrato_c0:
    ; C0: sine wave
    mov  eax, ecx
    and  ecx, 1Fh
    shr  eax, 6
    lea  r10, sin127
    movzx edx, byte  [r10+rcx]
    sbb  eax, eax
    xor  edx, eax
    sub  edx, eax
vibrato_default:
    movsx eax, byte  [rsi + uF_CHAN_vibdepth-2]
    imul edx
    sar  eax, 5
    ret
    %endif

Vibrato:
; cptr+2 = RSI
    %if TREMOLO_ON
    call VibratoOrTremolo
    sar  eax, 1
    %else
    movzx ecx, byte  [rsi + uF_CHAN_vibpos-2]
    mov  al, byte  [rsi + uF_CHAN_wavecontrol-2]
    mov  edx, ecx
    add  dl, byte  [rsi + uF_CHAN_vibspeed-2]
    and  edx, 3Fh
    and  eax, 3
    mov  byte  [rsi + uF_CHAN_vibpos-2], dl
    jz   vibrato_c0_2
    rol  ecx, 27
    sbb  edx, edx
    xor  edx, 7Fh
    or   edx, 1
    dec  eax
    jnz  vibrato_default_2
    shr  edx, 24
    ror  ecx, 23
    add  edx, ecx
    neg  edx
    jmp  vibrato_default_2
vibrato_c0_2:
    mov  eax, ecx
    and  ecx, 1Fh
    shr  eax, 6
    lea  r10, sin127
    movzx edx, byte  [r10+rcx]
    sbb  eax, eax
    xor  edx, eax
    sub  edx, eax
vibrato_default_2:
    movsx eax, byte  [rsi + uF_CHAN_vibdepth-2]
    imul edx
    sar  eax, 6
    %endif
    mov  dword  [rsi + uF_CHAN_freqdelta-2], eax
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_FREQ
    ret
%endif

%if TREMOLO_ON
Tremolo:
; cptr+2 = RSI
    %if VIBRATO_OR_VOLSLIDE
    push rsi
    add  rsi, uF_CHAN_tremolopos-uF_CHAN_vibpos
    call VibratoOrTremolo
    pop  rsi
    %else
    movzx ecx, byte  [rsi + uF_CHAN_tremolopos-2]
    mov  al, byte  [rsi + uF_CHAN_wavecontrol-2]
    mov  edx, ecx
    add  dl, byte  [rsi + uF_CHAN_tremolospeed-2]
    and  edx, 3Fh
    and  eax, 3
    mov  byte  [rsi + uF_CHAN_tremolopos-2], dl
    jz   tremolo_c0
    rol  ecx, 27
    sbb  edx, edx
    xor  edx, 7Fh
    or   edx, 1
    dec  eax
    jnz  tremolo_default
    shr  edx, 24
    ror  ecx, 23
    add  edx, ecx
    neg  edx
    jmp  tremolo_default
tremolo_c0:
    mov  eax, ecx
    and  ecx, 1Fh
    shr  eax, 6
    lea  r10, sin127
    movzx edx, byte  [r10+rcx]
    sbb  eax, eax
    xor  edx, eax
    sub  edx, eax
tremolo_default:
    movsx eax, byte  [rsi + uF_CHAN_tremolodepth-2]
    imul edx
    sar  eax, 5
    %endif
    mov  dword  [rsi + uF_CHAN_voldelta-2], eax
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    ret
%endif

%if PORTATO_OR_VOLSLIDE
Portamento:
; cptr+2 = RSI
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_FREQ
    mov  eax, dword  [rsi + uF_CHAN_freq-2]
    mov  ecx, dword  [rsi + uF_CHAN_portatarget-2]
    movzx edx, byte  [rsi + uF_CHAN_portaspeed-2]
    shl  edx, 2
    sub  eax, ecx
    jg   porta_do_sub
    add  eax, edx
    jg   _do_trim
    jmp  _no_trim
porta_do_sub:
    sub  eax, edx
    jl   _do_trim
_no_trim:
    add  ecx, eax
_do_trim:
    mov  dword  [rsi + uF_CHAN_freq-2], ecx
    ret
%endif

; ------------------------------------------------------------- ENVELOPE
%if VOLUME_OR_PANENVELOPE
Envelope:
; cptr+2   = RSI
; env_iptr = RCX
; control  = AL
env_type      EQU -8
envstopped    EQU -16
envdelta      EQU -24
env_value     EQU -32
valfrac       EQU -40
env_tick      EQU -48
sustain_loop  EQU -52; dword: sustain, loopstart, loopend
sustain_l1    EQU -51; byte 1 of sustain_loop
sustain_l2    EQU -50; byte 2 of sustain_loop
env_next      EQU -56
env_pos       EQU -60
    push rdi
    push rbx
    push rbp
    mov  rbp, rsp
    sub  rsp, 64

    ; initialize local vars with PAN/VOL data
    lea  rdi, [rcx + uF_INST_PANPoints]
    xor  ebx, ebx
    %if PANENVELOPE_ON
    mov  edx, dword  [rdi + uF_INST_PANsustain - uF_INST_PANPoints]
    mov  dword  [rbp+sustain_loop], edx
    mov  cl, byte  [rdi + uF_INST_PANtype - uF_INST_PANPoints]
    movzx edx, byte  [rdi + uF_INST_PANnumpoints - uF_INST_PANPoints]
    %endif
    or   byte  [rsi + uF_CHAN_notectrl-2], al
    %if PANENVELOPE_ON
        %if VOLUMEENVELOPE_ON
        cmp  al, FMUSIC_VOLUME
        %endif
    lea  rax, [rsi + uF_CHAN_envpanstopped-2]
    %endif
    %if VOLUMEENVELOPE_ON
        %if PANENVELOPE_ON
        jnz  pan_or_vol_ok
        %endif
        add  rbx, uF_CHAN_envvol-uF_CHAN_envpan; sign-extended -12
        mov  eax, dword  [rdi + uF_INST_VOLsustain - uF_INST_PANPoints]
        mov  dword  [rbp+sustain_loop], eax
        mov  cl, byte  [rdi + uF_INST_VOLtype - uF_INST_PANPoints]
        movzx edx, byte  [rdi + uF_INST_VOLnumpoints - uF_INST_PANPoints]
        lea  rax, [rsi + uF_CHAN_envvolstopped-2]
        add  rdi, uF_INST_VOLPoints - uF_INST_PANPoints
pan_or_vol_ok:
    %endif
    cmp  byte  [rax], dh
    jne  goto_envelope_ret

    mov  dword  [rbp+env_type], ecx
    mov  qword  [rbp+envstopped], rax
    lea  rcx, [rsi + rbx + uF_CHAN_envpanpos-2]
    lea  rax, [rsi + rbx + uF_CHAN_envpandelta-2]
    mov  qword  [rbp+envdelta], rax
    lea  rax, [rsi + rbx + uF_CHAN_envpan-2]
    mov  qword  [rbp+env_value], rax
    lea  rax, [rsi + rbx + uF_CHAN_envpanfrac-2]
    lea  rbx, [rsi + rbx + uF_CHAN_envpantick-2]
    mov  qword  [rbp+valfrac], rax
    mov  qword  [rbp+env_tick], rbx

    mov  eax, dword  [rcx]
    cmp  eax, edx; if(*pos >= numpoints) out of bound
    jge  envelope_done
    movzx eax, word  [rdi + rax*4]
    cmp  [rbx], eax
    jnz  add_envdelta
    test byte  [rbp+env_type], FMUSIC_ENVELOPE_LOOP
    jz   loop_ok
    movzx eax, byte  [rbp+sustain_l2]
    cmp  [rcx], eax
    jnz  loop_ok
    movzx eax, byte  [rbp+sustain_l1]
    mov  [rcx], eax
    movzx eax, word  [rdi + rax*4]
    mov  [rbx], eax
loop_ok:
    mov  eax, dword  [rcx]
    mov  dword  [rbp+env_pos], eax
    lea  rax, [rdi + rax*4]
    dec  edx
    movzx ebx, word  [rax]
    cmp  [rcx], edx
    mov  edi, dword  [rax+4]; packed tick/volume of next point
    movzx eax, word  [rax+2]
    mov  dword  [rbp+env_next], edi
    mov  rdx, qword  [rbp+env_value]
    mov  [rdx], eax
    jne  env_continue
    mov  rax, qword  [rbp+envstopped]
    inc  byte  [rax]
goto_envelope_ret:
    jmp  Envelope_Ret
env_continue:
    shl  eax, 16
    sub  edi, eax
    xchg eax, edi
    xor  ax, ax
    ; sustain
    test byte  [rbp+env_type], FMUSIC_ENVELOPE_SUSTAIN
    jz   not_sustain
    movzx edx, byte  [rbp+sustain_loop]
    cmp  dword  [rbp+env_pos], edx
    jne  not_sustain
    cmp  byte  [rsi + uF_CHAN_keyoff-2], al
    je   Envelope_Ret
not_sustain:
    ; interpolate 2 points to find delta step
    inc  dword  [rcx]
    mov  rcx, qword  [rbp+valfrac]
    mov  [rcx], edi
    mov  rdi, qword  [rbp+envdelta]
    movzx ecx, word  [rbp+env_next]
    and  dword  [rdi], 0
    sub  ecx, ebx
    jz   envelope_done
    cdq
    idiv ecx
    mov  [rdi], eax
    jmp  envelope_done
add_envdelta:
    mov  rax, qword  [rbp+envdelta]
    mov  ecx, dword  [rax]
    mov  rax, qword  [rbp+valfrac]
    add  [rax], ecx
envelope_done:
    mov  rdx, qword  [rbp+env_tick]
    mov  rax, qword  [rbp+valfrac]
    mov  rcx, qword  [rbp+env_value]
    mov  eax, dword  [rax]
    inc  dword  [rdx]
    sar  eax, 16
    mov  [rcx], eax
Envelope_Ret:
    leave
    pop  rbx
    pop  rdi
    ret
%endif

; ------------------------------------------------------------- VOLUME BYTE
%if VOLUMEBYTE_ON
VolByte:
; volume = EDX
; cptr+2 = RSI
    sub  edx, 16
    jb   switch_volume
    cmp  edx, 40h
    ja   switch_volume
    mov  dword  [rsi + uF_CHAN_volume-2], edx
switch_volume:
    mov  eax, edx
    and  edx, 0Fh
    shr  eax, 4
    sub  eax, 5
    jz   case_6
    dec  eax
    jz   case_7
    dec  eax
    jz   case_6
    dec  eax
    jz   case_7
    sub  eax, 2
    jbe  case_AB
    dec  eax
    jz   case_C
    dec  eax
    jz   case_D
    dec  eax
    jz   case_E
    dec  eax
    jnz  vol_default
    ; case 0xF
    shl  dl, 4
    jz   vol_z
    mov  byte  [rsi + uF_CHAN_portaspeed-2], dl
vol_z:
    and  byte  [rsi + uF_CHAN_notectrl-2], NOT_FMUSIC_TRIGGER
    %if PORTATO_OR_VOLSLIDE
    mov  eax, dword  [rsi + uF_CHAN_period-2]
    mov  dword  [rsi + uF_CHAN_portatarget-2], eax
    %endif
vol_default:
    ret
case_6:
    neg  edx
case_7:
    add  dword  [rsi + uF_CHAN_volume-2], edx
    ret
case_AB:
    mov  byte  [rsi + rax + uF_CHAN_vibspeed-1], dl
    ret
case_C:
    shl  edx, 4
    mov  dword  [rsi + uF_CHAN_pan-2], edx
    xchg eax, edx
case_D:
    neg  edx
case_E:
    add  dword  [rsi + uF_CHAN_pan-2], edx
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
    ret
%endif

%if TREMOR_ON
Tremor:
; cptr+2 = RSI
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    mov  dx, word  [rsi + uF_CHAN_tremorpos-2]
    cmp  dl, dh
    jbe  inc_pos
    mov  ecx, dword  [rsi + uF_CHAN_volume-2]
    neg  ecx
    mov  dword  [rsi + uF_CHAN_voldelta-2], ecx
inc_pos:
    add  dh, byte  [rsi + uF_CHAN_tremoroff-2]
    cmp  dl, dh
    jbe  Tremor_Ret
    mov  dl, -1
Tremor_Ret:
    inc  edx
    mov  byte  [rsi + uF_CHAN_tremorpos-2], dl
    ret
%endif

SetBPM:
; bpm = ECX
    test ecx, ecx
    mov  eax, FSOUND_MixRate*5/2
    jz   SetBPM_Ret
    cdq
    div  ecx
SetBPM_Ret:
    mov  dword  [_mod + uF_MOD_mixer_samplespertick], eax
    ret

; ------------------------------------------------------------------
; Generated from src/core_loader64.inc by tools/masm2nasm.py (nasm) -- do not edit.
; ------------------------------------------------------------------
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
loadxm_pat_size     EQU -35; dword at pat+5 (rows | packedsize<<16)
loadxm_fnumpat      EQU -48
loadxm_sample_2     EQU -96
loadxm_s0loopmode   EQU -78; sample_2 + 18
loadxm_s0bytes      EQU -82; sample_2 + 14
loadxm_s0looplen    EQU -88; sample_2 + 8
loadxm_s0loopstart  EQU -92; sample_2 + 4
loadxm_tmp          EQU -136
loadxm_tmp27        EQU -109; tmp + 27
loadxm_tmp29        EQU -107; tmp + 29

    push rbx
    push rsi
    push rdi
    push rbp
    mov  rbp, rsp
    sub  rsp, 152

    ; *** OPEN THE INPUT
    mov  rax, qword  [uFMOD_fopen]
    call rax

    ; *** READ THE XM HEADER (336 bytes) STRAIGHT INTO _mod
    lea  rsi, _mod
    mov  rax, rsi
    mov  edx, uF_MOD_size
    call qword  [uFMOD_fread]

    xor  ecx, ecx
    mov  eax, dword  [rsi + uF_MOD_mixer_samplespertick]; header size
    lea  eax, [rax+60]
    mov  dword  [rbp + loadxm_count1], 0
    call uFMOD_lseek; pos=EAX, org=0
    xor  eax, eax

%if INFO_API_ON
    ; *** SAVE TRACK TITLE (ANSI)
    lea  rdx, [rsi+17]
    lea  rdi, szTtl
    mov  ecx, 20
loadxm_ttl:
    mov  al, byte  [rdx]
    inc  rdx
    cmp  al, 20h
    jl   loadxm_ttl_ok
    stosb
loadxm_ttl_ok:
    dec  ecx
    jnz  loadxm_ttl
    xor  eax, eax
    stosd; null-terminate
%else
    xor  eax, eax
%endif

    ; *** COUNT THE NUMBER OF PATTERNS
    movzx ecx, word  [rsi + uF_MOD_numorders]
    movzx ebx, word  [rsi + uF_MOD_numpatternsmem]
    neg  ebx
    mov  rdi, rsi
    sbb  edx, edx
    and  ecx, edx
    neg  ebx
    dec  ecx
    movzx edx, dl
    mov  dword  [rbp + loadxm_fnumpat_cnt], ebx
%if CHK4VALIDITY
    cmp  ecx, edx
    ja   loadxm_fail
%endif
loadxm_for_pats:
    mov  dl, byte  [rsi + uF_MOD_orderlist]
    cmp  edx, eax
    jbe  loadxm_for_continue
    xchg eax, edx
loadxm_for_continue:
    inc  rsi
    dec  ecx
    jns  loadxm_for_pats
    mov  dword  [rbp + loadxm_numpat], eax
    inc  eax
    mov  rsi, rdi
    movzx edx, word  [rsi + uF_MOD_numorders]

    ; *** ALLOCATE PATTERN ARRAY & CHANNEL POOLS
    mov  ebx, dword  [rbp + loadxm_fnumpat_cnt]
    cmp  eax, ebx
    jae  loadxm_pats_ok2
    xchg eax, ebx
loadxm_pats_ok2:
    movzx ecx, byte  [rsi + uF_MOD_numinsts]
    imul ecx, uF_INST_size
    mov  word  [rsi + uF_MOD_numpatternsmem], ax
    mov  edx, eax
    imul edx, uF_PAT_size
    lea  edi, [rcx + rdx]
    mov  eax, edi
    sub  edi, ecx; edi = pattern array bytes
    movzx ecx, byte  [rsi + uF_MOD_numchannels_xm]
%if CHK4VALIDITY
    cmp  ecx, 64
    jle  loadxm_numchan_ok
    xor  ecx, ecx
loadxm_numchan_ok:
%endif
    mov  dword  [rsi + uF_MOD_numchannels], ecx
    imul ebx, ecx, FSOUND_CHANNEL_size*2
%if CHK4VALIDITY
    test ebx, ebx
    jz   loadxm_fail
%endif
    mov  dword  [rbp + loadxm_count2], ecx
    imul edx, ecx, uF_CHAN_size
    add  edx, ebx
    add  eax, edx
    call alloc
    test rax, rax
    jz   loadxm_fail
    lea  rdx, [rax + rbx]; uFMOD_Ch pool base
    mov  qword  [rsi + uF_MOD_Channels], rax
    mov  qword  [rsi + uF_MOD_uFMOD_Ch], rdx
loop_2:
    mov  byte  [rax + FSOUND_CHANNEL_speedhi], 1
    mov  qword  [rdx + uF_CHAN_cptr], rax
    add  rax, FSOUND_CHANNEL_size*2
    add  rdx, uF_CHAN_size
    dec  dword  [rbp + loadxm_count2]
    jnz  loop_2
    mov  qword  [rsi + uF_MOD_pattern], rdx
    add  rdi, rdx
    movzx ecx, word  [rsi + uF_MOD_defaultbpm]
    mov  qword  [rsi + uF_MOD_instrument], rdi
    mov  rdi, rdx; pattern array base
    call SetBPM
    mov  eax, dword  [rsi + uF_MOD_numchannels]
    movzx ecx, word  [rsi + uF_MOD_defaultspeed]
%if GLOBALVOL_ON
    mov  dword  [rsi + uF_MOD_globalvolume], 64
%endif
    mov  dword  [rsi + uF_MOD_speed], ecx
    mov  eax, dword  [rbp + loadxm_fnumpat_cnt]

    ; *** READ & UNPACK PATTERNS
loadxm_load_pats:
    lea  rax, [rbp + loadxm_pat]
    mov  edx, 9
    call qword  [uFMOD_fread]
    mov  eax, dword  [rbp + loadxm_pat_size]
    mov  ecx, dword  [rsi + uF_MOD_numchannels]
    cmp  eax, 10000h
    mov  dword  [rdi], eax
    movzx eax, ax
    jb   loadxm_ldpats_continue; skip an empty pattern
%if CHK4VALIDITY
    cmp  eax, 257
    sbb  edx, edx
    and  eax, edx
    jz   loadxm_fail
%endif
    mul  ecx
    mov  dword  [rbp + loadxm_count2], eax
    lea  eax, [rax+rax*4]; x SIZE FMUSIC_NOTE
    call alloc
    test rax, rax
    jz   loadxm_fail
    mov  qword  [rdi + uF_PAT_data], rax
    mov  rbx, rax

loadxm_for_rowsxchan:
    push rsi
    mov  rsi, qword  [uFMOD_fread]
    xor  edx, edx
    lea  rax, [rbp + loadxm_skip]
    inc  edx
    call rsi
    movzx edx, byte  [rbp + loadxm_skip]
    test dl, 80h
    jz   loadxm_noskip
    and  edx, 1
    jz   loadxm_nonote
    mov  rax, rbx
    call rsi
loadxm_nonote:
    test byte  [rbp + loadxm_skip], 2
    jz   loadxm_nonumber
    xor  edx, edx
    lea  rax, [rbx+1]
    inc  edx
    call rsi
loadxm_nonumber:
    test byte  [rbp + loadxm_skip], 4
    jz   loadxm_novolume
    xor  edx, edx
    lea  rax, [rbx+2]
    inc  edx
    call rsi
loadxm_novolume:
    test byte  [rbp + loadxm_skip], 8
    jz   loadxm_noeffect
    xor  edx, edx
    lea  rax, [rbx+3]
    inc  edx
    call rsi
loadxm_noeffect:
    test byte  [rbp + loadxm_skip], 16
    jz   loadxm_isnote97
    xor  edx, edx
    lea  rax, [rbx+4]
    inc  edx
    jmp  loadxm_skip_read
loadxm_noskip:
    test edx, edx
    jz   loadxm_skip_z
    mov  byte  [rbx], dl
loadxm_skip_z:
    lea  rax, [rbx+1]
    mov  dl, 4
loadxm_skip_read:
    call rsi
loadxm_isnote97:
    pop  rsi
    inc  rbx
    mov  dl, byte  [rsi + uF_MOD_numinsts]
    cmp  byte  [rbx], dl
    jbe  loadxm_number_ok
    mov  byte  [rbx], 0
loadxm_number_ok:
    add  rbx, 4
    dec  dword  [rbp + loadxm_count2]
    jnz  loadxm_for_rowsxchan

loadxm_ldpats_continue:
    inc  dword  [rbp + loadxm_count1]
    mov  eax, dword  [rbp + loadxm_count1]
    mov  eax, dword  [rbp + loadxm_fnumpat_cnt]
    add  rdi, uF_PAT_size
    cmp  eax, dword  [rbp + loadxm_count1]
    ja   loadxm_load_pats

    ; allocate and clear any extra patterns
    mov  ecx, dword  [rbp + loadxm_numpat]
    cmp  ecx, eax
    jb   loadxm_extrapats_ok
    mov  rbx, qword  [rsi + uF_MOD_pattern]
    mov  eax, dword  [rsi + uF_MOD_numchannels]
    push rsi
    mov  edx, ecx
    imul edx, uF_PAT_size
    lea  rsi, [rbx + rdx]
    lea  edi, [eax+eax*4]
    shl  edi, 6; numchannels*64*SIZE FMUSIC_NOTE
loadxm_for_extrapats:
    dec  dword  [rbp + loadxm_numpat]
    mov  eax, edi
    mov  byte  [rsi], 64
    call alloc
    test rax, rax
    jz   loadxm_fail
    mov  qword  [rsi + uF_PAT_data], rax
    sub  rsi, uF_PAT_size
    mov  eax, dword  [rbp + loadxm_fnumpat_cnt]
    cmp  dword  [rbp + loadxm_numpat], eax
    jae  loadxm_for_extrapats
    pop  rsi
loadxm_extrapats_ok:
    xor  eax, eax
    mov  dword  [rsi + uF_MOD_mixer_samplesleft], eax
    mov  dword  [rsi + uF_MOD_tick], eax
%if PATTERNDELAY_ON
    lea  rdi, [rsi + uF_MOD_patterndelay]
    stosd
%else
    lea  rdi, [rsi + uF_MOD_nextorder]
%endif
    stosd
    stosd

    ; *** LOAD INSTRUMENTS
    mov  al, byte  [rsi + uF_MOD_numinsts]
    test al, al
    jz   loadxm_ret1
    mov  byte  [rbp + loadxm_count1], al
    mov  rbx, qword  [rsi + uF_MOD_instrument]

loadxm_for_instrs:
    lea  rax, [rbp + loadxm_tmp]
    mov  edx, 33
    call qword  [uFMOD_fread]
    mov  esi, dword  [rbp + loadxm_tmp]; first sample offset
    mov  dl, byte  [rbp + loadxm_tmp27]
    movzx eax, dl
    sub  esi, 33
    test dl, dl
    jz   loadxm_inst_ok
%if CHK4VALIDITY
    xor  eax, eax
    cmp  dword  [rbp + loadxm_tmp29], 41
    sbb  ecx, ecx
    not  ecx
    or   edx, ecx
    cmp  dl, 16
    ja   loadxm_fail
%endif
    mov  edx, 208
    lea  rax, [rbx + uF_INST_keymap]
    sub  esi, edx
    call qword  [uFMOD_fread]
loadxm_inst_ok:
    xor  ecx, ecx
    xchg eax, esi
    inc  ecx
    call uFMOD_lseek

    lea  rdx, [rbx + uF_INST_VOLfade]
    xor  eax, eax
    mov  cx, word  [rdx]
    shl  ecx, 1
    cmp  byte  [rdx + uF_INST_VOLnumpoints - uF_INST_VOLfade], 2
    mov  word  [rdx], cx
    jnb  ladxm_voltype_ok
    mov  byte  [rdx + uF_INST_VOLtype - uF_INST_VOLfade], al
ladxm_voltype_ok:
    cmp  byte  [rdx + uF_INST_PANnumpoints - uF_INST_VOLfade], 2
    jnb  loadxm_PANtype_ok
    mov  byte  [rdx + uF_INST_PANtype - uF_INST_VOLfade], al
loadxm_PANtype_ok:
    cmp  byte  [rbp + loadxm_tmp27], al
    je   loadx_for_loadsamp_end
    mov  dword  [rbp + loadxm_numpat], eax; sample index = 0
    mov  qword  [rbp + loadxm_fnumpat], rbx; sample pointer array

loadxm_for_samp:
    lea  rax, [rbp + loadxm_sample_2]
    mov  edx, dword  [rbp + loadxm_tmp29]
    cmp  edx, 40; the buffer holds the 40-byte XM sample header
    jbe  loadxm_ssh_ok
    mov  edx, 40
loadxm_ssh_ok:
    call qword  [uFMOD_fread]
    mov  esi, dword  [rbp + loadxm_s0loopstart]
    mov  edi, dword  [rbp + loadxm_s0looplen]
    mov  al, byte  [rbp + loadxm_s0bytes]
    mov  ecx, eax
    shr  eax, 4
    and  al, 1
    mov  byte  [rbp + loadxm_s0bytes], al
    jz   loadxm_s0bytes_ok
    shr  dword  [rbp + loadxm_sample_2], 1
    shr  esi, 1
    shr  edi, 1
loadxm_s0bytes_ok:
    mov  eax, dword  [rbp + loadxm_sample_2]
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
    mov  dword  [rbp + loadxm_s0loopstart], esi
    mov  dword  [rbp + loadxm_s0looplen], edi
    mov  byte  [rbp + loadxm_s0loopmode], cl
    lea  eax, [rax+rax+32]; length*2 + sizeof(FSOUND_SAMPLE)
    call alloc
    test rax, rax
    jz   loadxm_fail
    mov  rcx, qword  [rbp + loadxm_fnumpat]
    mov  qword  [rcx], rax
    inc  dword  [rbp + loadxm_numpat]
    add  qword  [rbp + loadxm_fnumpat], 8
    push 5
    mov  rdi, rax; destination sample struct
    mov  eax, dword  [rbp + loadxm_numpat]
    pop  rcx
    cmp  al, byte  [rbp + loadxm_tmp27]
    lea  rsi, [rbp + loadxm_sample_2]
    rep  movsd
    jb   loadxm_for_samp

    ; *** LOAD SAMPLE DATA
    mov  dword  [rbp + loadxm_numpat], ecx; zero the sample index
loadx_for_loadsamp:
    mov  rsi, qword  [rbx + rcx*8]
    xor  eax, eax
    mov  edx, dword  [rsi]
    mov  ch, byte  [rsi + uF_SAMP_Resved]
    mov  cl, byte  [rsi + uF_SAMP_bytes]
%if CHK4VALIDITY
    test edx, 0FFC00000h
    jnz  loadxm_fail
%endif
    add  rsi, uF_SAMP_buff
%if ADPCM_ON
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
    call qword  [uFMOD_fread]; compression table
    pop  rdx
    mov  rax, rdi
    call qword  [uFMOD_fread]; compressed data
    mov  rdx, rsi
    xor  ecx, ecx
loadxm_unpack_loop:
    cmp  rdx, rdi
    jge  loadxm_unpack_ok
    mov  al, byte  [rdi]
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
    mov  dword  [rdx], ecx
    shr  ecx, 16
    add  rdx, 4
    jmp  loadxm_unpack_loop
loadxm_unpack_ok:
    pop  rbx
    jmp  loadxm_chk_loop_bidi
loadxm_regular_samp:
%endif
    shl  edx, cl
    mov  rax, rsi
    call qword  [uFMOD_fread]
    mov  ecx, dword  [rsi + uF_SAMP__length - uF_SAMP_buff]
    lea  rdi, [rcx+rsi]
    lea  rax, [rdi+rcx]
    xor  edx, edx
    cmp  byte  [rsi + uF_SAMP_bytes - uF_SAMP_buff], dl
    jne  loadxm_16bit_ok
    ; promote 8-bit samples to 16-bit
loadxm_to16bits:
    dec  rax
    dec  rdi
    dec  rax
    mov  dh, byte  [rdi]
    cmp  rax, rdi
    mov  word  [rax], dx
    ja   loadxm_to16bits
    xor  edx, edx
loadxm_16bit_ok:
    mov  rax, rsi
loadxm_do_delta_conv:
    add  dx, word  [rax]
    mov  word  [rax], dx
    dec  ecx
    lea  rax, [rax+2]
    jg   loadxm_do_delta_conv
    js   loadxm_loops_ok
loadxm_chk_loop_bidi:
    mov  eax, dword  [rsi + uF_SAMP_looplen - uF_SAMP_buff]
    mov  ecx, dword  [rsi + uF_SAMP_loopstart - uF_SAMP_buff]
    add  eax, ecx
    cmp  byte  [rsi + uF_SAMP_loopmode - uF_SAMP_buff], 2
    lea  rax, [rsi + rax*2]
    jnz  loadxm_chk_loop_normal
    mov  cx, word  [rax-2]
    jmp  loadxm_fix_loop
loadxm_chk_loop_normal:
    cmp  byte  [rsi + uF_SAMP_loopmode - uF_SAMP_buff], 1
    jnz  loadxm_loops_ok
    mov  cx, word  [rsi + rcx*2]
loadxm_fix_loop:
    mov  word  [rax], cx
loadxm_loops_ok:
    inc  dword  [rbp + loadxm_numpat]
    mov  ecx, dword  [rbp + loadxm_numpat]
    cmp  cl, byte  [rbp + loadxm_tmp27]
    jb   loadx_for_loadsamp

loadx_for_loadsamp_end:
    add  rbx, uF_INST_size
    dec  byte  [rbp + loadxm_count1]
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

; ------------------------------------------------------------------
; Generated from src/core_note64.inc by tools/masm2nasm.py (nasm) -- do not edit.
; ------------------------------------------------------------------
; CORE_NOTE64.INC
; ---------------
; uFMOD x64 port: per-row note processing (DoNote) and S1/S2 handlers.

DoNote:
; RSI = &_mod+36
; ECX = pattern array base (uF_PAT*)
var_mod         EQU -8; QWORD
donote_sptr     EQU -16; QWORD
donote_iptr     EQU -24; QWORD
donote_jumpflag EQU -28
donote_porta    EQU -32
donote_oldpan   EQU -36
donote_currtick EQU -40
donote_oldfreq  EQU -44

    push rsi
    push rdi
    push r12
    push r13
    push r14
    push r15
    push rbp
    mov  rbp, rsp
    sub  rsp, 64

    mov  r12, rsi
    mov  qword  [rbp+var_mod], rsi

    ; point the note pointer at the current pattern/row/channel
    mov  eax, dword  [rsi + uF_MOD_order - 36]
    movzx ebx, byte  [rsi + rax + uF_MOD_orderlist - 36]
    mov  eax, dword  [rsi + uF_MOD_row - 36]
    imul ebx, uF_PAT_size
    lea  rbx, [rcx + rbx]
    mov  r15, rbx; SW_Fill expects EBX=pattern ptr on return
    mov  ecx, dword  [rsi + uF_MOD_numchannels - 36]
%if PATTERNBREAK_ON
    %if PATTERNJUMP_ON
    mov  byte  [rbp+donote_jumpflag], ch
    %endif
%endif
    mul  ecx
    lea  rdi, [rax+rax*4]; x SIZE FMUSIC_NOTE
    mov  rdx, qword  [rbx + uF_PAT_data]
    test rdx, rdx
    jz   donote_exit
    add  rdi, rdx; note pointer
    imul ecx, uF_CHAN_size
    test ecx, ecx
    jz   donote_exit
    mov  r13, qword  [rsi + uF_MOD_uFMOD_Ch - 36]
    add  r13, 2
    lea  r14, [r13 + rcx]; channel loop end
    mov  rsi, r13

donote_for_channels:
    mov  bl, byte  [rdi + uF_NOTE_eparam]
    mov  al, byte  [rdi + uF_NOTE_effect]
    and  ebx, 0Fh
    cmp  al, FMUSIC_XM_PORTATO
    je   donote_doporta
    cmp  al, FMUSIC_XM_PORTATOVOLSLIDE
donote_doporta:
    setz byte  [rbp+donote_porta]
    ; store note and instrument number if present
    mov  cl, byte  [rdi + uF_NOTE_number]
    jz   donote_rem_note
    dec  cl
    js   donote_rem_inst
    mov  byte  [rsi + uF_CHAN_inst-2], cl
donote_rem_inst:
    mov  cl, byte  [rdi]
    dec  ecx
    cmp  cl, 96
    jae  donote_rem_note
    mov  byte  [rsi + uF_CHAN_note-2], cl
donote_rem_note:
    movzx ecx, byte  [rsi + uF_CHAN_inst-2]
    imul ecx, uF_INST_size
    mov  rax, qword  [rbp+var_mod]
    mov  r8, qword  [rax + uF_MOD_instrument - 36]
    add  r8, rcx; r8 = instrument pointer
    movzx eax, byte  [rsi + uF_CHAN_note-2]
    mov  al, byte  [r8 + rax + uF_INST_keymap]
    cmp  al, 16
    mov  qword  [rbp+donote_iptr], r8
    jae  donote_set_sptr
    mov  rdx, qword  [r8 + rax*8 + uF_INST_sample]
donote_set_sptr:
    test rdx, rdx
    jnz  donote_valid_sptr
    lea  rdx, DummySamp
donote_valid_sptr:
    mov  qword  [rbp+donote_sptr], rdx
%if NOTEDELAY_ON
    mov  ecx, dword  [rsi + uF_CHAN_freq-2]
    mov  eax, dword  [rsi + uF_CHAN_volume-2]
    mov  dword  [rbp+donote_oldfreq], ecx
    mov  ecx, dword  [rsi + uF_CHAN_pan-2]
    mov  dword  [rbp+donote_currtick], eax
    mov  dword  [rbp+donote_oldpan], ecx
%endif
%if TREMOLO_ON
    mov  al, byte  [rdi + uF_NOTE_effect]
    cmp  al, FMUSIC_XM_TREMOLO
    je   donote_tremolo_vol
    cmp  byte  [rsi + uF_CHAN_recenteffect-2], FMUSIC_XM_TREMOLO
    jne  donote_tremolo_vol
    mov  ecx, dword  [rsi + uF_CHAN_voldelta-2]
    add  dword  [rsi + uF_CHAN_volume-2], ecx
donote_tremolo_vol:
    mov  byte  [rsi + uF_CHAN_recenteffect-2], al
%endif
    xor  ecx, ecx
    mov  dword  [rsi + uF_CHAN_voldelta-2], ecx
    mov  dword  [rsi + uF_CHAN_freqdelta-2], ecx
    mov  byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME_OR_FREQ

    ; PROCESS NOTE
    mov  cl, byte  [rdi]
    dec  ecx
    cmp  cl, 96
    jae  donote_note_ok
    movsx eax, byte  [rdx + uF_SAMP_relative]
    add  ecx, eax
    mov  rax, qword  [rbp+var_mod]
    mov  byte  [rsi + uF_CHAN_realnote-2], cl
    test byte  [rax + uF_MOD_flags - 36], 1
    je   donote_flagsn1
    mov  rax, qword  [rbp+donote_sptr]
    movsx eax, byte  [rax + uF_SAMP_finetune]
    cdq
    shl  ecx, 6
    sub  eax, edx
    sar  eax, 1
    lea  eax, [rcx+rax-7680]
    neg  eax
%if AMIGAPERIODS_ON
    jmp  donote_chk_porta
donote_flagsn1:
    xchg eax, ecx
    mov  rcx, qword  [rbp+donote_sptr]
    call AmigaPeriod
donote_chk_porta:
    mov  dword  [rsi + uF_CHAN_period-2], eax
%else
    mov  dword  [rsi + uF_CHAN_period-2], eax
donote_flagsn1:
    mov  eax, dword  [rsi + uF_CHAN_period-2]
%endif
    cmp  byte  [rbp+donote_porta], 0
    jne  donote_freq_ok
    mov  dword  [rsi + uF_CHAN_freq-2], eax
donote_freq_ok:
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_TRIGGER

donote_note_ok:
    ; PROCESS INSTRUMENT NUMBER
    cmp  byte  [rdi + uF_NOTE_number], 0
    je   donote_zcptr_ok
    mov  rax, qword  [rbp+donote_sptr]
    push rdi
    mov  ecx, 9
    movzx ecx, byte  [rax + uF_SAMP_defvol]
    mov  dword  [rsi + uF_CHAN_volume-2], ecx
    mov  ecx, 9
    movzx eax, byte  [rax + uF_SAMP_defpan]
    mov  dword  [rsi + uF_CHAN_pan-2], eax
    mov  dword  [rsi + uF_CHAN_envvol-2], 64
    mov  dword  [rsi + uF_CHAN_envpan-2], 32
    mov  dword  [rsi + uF_CHAN_fadeoutvol-2], 65536
    lea  rdi, [rsi + uF_CHAN_envvoltick-2]
    xor  eax, eax
    rep  stosd
    ; retrigger tremolo and vibrato waveforms
    mov  cl, byte  [rsi + uF_CHAN_wavecontrol-2]
    pop  rdi
    cmp  cl, 4Fh
    jge  z_tremolopos_ok
    mov  byte  [rsi + uF_CHAN_tremolopos-2], al
z_tremolopos_ok:
    test cl, 0Ch
    jnz  z_vibpos_ok
    mov  byte  [rsi + uF_CHAN_vibpos-2], al
z_vibpos_ok:
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME_OR_PAN

donote_zcptr_ok:
%if VOLUMEBYTE_ON
    movzx edx, byte  [rdi + uF_NOTE_uvolume]
    call VolByte
%endif
    ; PROCESS KEY OFF
    cmp  byte  [rdi], 97
    jae  donote_set_keyoff
    cmp  byte  [rdi + uF_NOTE_effect], FMUSIC_XM_KEYOFF
    jne  donote_keyoff_ok
donote_set_keyoff:
    inc  byte  [rsi + uF_CHAN_keyoff-2]
donote_keyoff_ok:
    ; PROCESS ENVELOPES
%if VOLUMEENVELOPE_ON
    mov  rcx, qword  [rbp+donote_iptr]
    test byte  [rcx + uF_INST_VOLtype], 1
    jz   donote_no_voltype
    mov  al, FMUSIC_VOLUME
    call Envelope
    jmp  donote_volenv_ok
donote_no_voltype:
%endif
    cmp  byte  [rsi + uF_CHAN_keyoff-2], 0
    je   donote_volenv_ok
    and  dword  [rsi + uF_CHAN_envvol-2], 0
donote_volenv_ok:
%if PANENVELOPE_ON
    mov  rcx, qword  [rbp+donote_iptr]
    test byte  [rcx + uF_INST_PANtype], 1
    je   donote_no_pantype
    mov  al, FMUSIC_PAN
    call Envelope
donote_no_pantype:
%endif
    ; PROCESS VOLUME FADEOUT
    cmp  byte  [rsi + uF_CHAN_keyoff-2], 0
    mov  rcx, qword  [rbp+donote_iptr]
    je   donote_fadevol_ok
    movzx eax, word  [rcx + uF_INST_VOLfade]
    sub  dword  [rsi + uF_CHAN_fadeoutvol-2], eax
    jns  donote_fadevol_ok
    and  dword  [rsi + uF_CHAN_fadeoutvol-2], 0
donote_fadevol_ok:
    ; PROCESS TICK 0 EFFECTS
    movzx eax, byte  [rdi + uF_NOTE_effect]
    dec  eax
    movzx edx, byte  [rdi + uF_NOTE_eparam]
%if EXTRAFINEPORTA_ON
    cmp  al, 32
%else
    %if TREMOR_ON
    cmp  al, 28
    %else
        %if MULTIRETRIG_ON
        cmp  al, 26
        %else
            %if PANSLIDE_ON
            cmp  al, 24
            %else
                %if SETENVELOPEPOS_ON
                cmp  al, 20
                %else
                    %if GLOBALVOLSLIDE_ON
                    cmp  al, 16
                    %else
                        %if SETGLOBALVOLUME_ON
                        cmp  al, 15
                        %else
                            %if SETSPEED_ON
                            cmp  al, 14
                            %else
                            cmp  al, 13
                            %endif
                        %endif
                    %endif
                %endif
            %endif
        %endif
    %endif
%endif
    ja   donote_s1_brk
    lea  r10, S1_TBL
    test edx, edx
    call qword  [r10 + rax*8]
donote_s1_brk:
%if INSTRUMENTVIBRATO_ON
    push qword  [rbp+donote_iptr]
%endif
    push qword  [rbp+donote_sptr]
    call DoFlags
    add  rsi, uF_CHAN_size
    add  rdi, uF_NOTE_size
    cmp  rsi, r14
    jl   donote_for_channels

donote_exit:
    mov  rbx, r15; return pattern pointer in EBX
    leave
    pop  r15
    pop  r14
    pop  r13
    pop  r12
    pop  rdi
    pop  rsi
    ret

S1_r:
    ret

S1_TBL:
%if PORTAUP_OR_DOWN_ON
    dq S1_C1, S1_C1
%else
    dq S1_r, S1_r
%endif
%if PORTATO_ON
    dq S1_C3
%else
    dq S1_r
%endif
%if VIBRATO_ON
    dq S1_C4
%else
    dq S1_r
%endif
%if PORTATOVOLSLIDE_ON
    dq S1_C5
%else
    dq S1_r
%endif
%if VIBRATOVOLSLIDE_ON
    dq S1_C6
%else
    dq S1_r
%endif
%if TREMOLO_ON
    dq S1_C7
%else
    dq S1_r
%endif
%if SETPANPOSITION_ON
    dq S1_C8
%else
    dq S1_r
%endif
%if SETSAMPLEOFFSET_ON
    dq S1_C9
%else
    dq S1_r
%endif
%if VOLUMESLIDE_ON
    dq S1_C10
%else
    dq S1_r
%endif
%if PATTERNJUMP_ON
    dq S1_C11
%else
    dq S1_r
%endif
%if SETVOLUME_ON
    dq S1_C12
%else
    dq S1_r
%endif
%if PATTERNBREAK_ON
    dq S1_C13
%else
    dq S1_r
%endif
    dq S1_C14
%if EXTRAFINEPORTA_ON
    %if SETSPEED_ON
        dq S1_C15
    %else
        dq S1_r
    %endif
    %if SETGLOBALVOLUME_ON
        dq S1_C16
    %else
        dq S1_r
    %endif
    %if GLOBALVOLSLIDE_ON
        dq S1_C17
    %else
        dq S1_r
    %endif
    dq S1_r
    dq S1_r
    dq S1_r
    %if SETENVELOPEPOS_ON
        dq S1_C21
    %else
        dq S1_r
    %endif
    dq S1_r
    dq S1_r
    dq S1_r
    %if PANSLIDE_ON
        dq S1_C25
    %else
        dq S1_r
    %endif
    dq S1_r
    %if MULTIRETRIG_ON
        dq S1_C27
    %else
        dq S1_r
    %endif
    dq S1_r
    %if TREMOR_ON
        dq S1_C29
    %else
        dq S1_r
    %endif
    dq S1_r
    dq S1_r
    dq S1_r
    dq S1_C33
%else
    %if TREMOR_ON
        %if SETSPEED_ON
            dq S1_C15
        %else
            dq S1_r
        %endif
        %if SETGLOBALVOLUME_ON
            dq S1_C16
        %else
            dq S1_r
        %endif
        %if GLOBALVOLSLIDE_ON
            dq S1_C17
        %else
            dq S1_r
        %endif
        dq S1_r
        dq S1_r
        dq S1_r
        %if SETENVELOPEPOS_ON
            dq S1_C21
        %else
            dq S1_r
        %endif
        dq S1_r
        dq S1_r
        dq S1_r
        %if PANSLIDE_ON
            dq S1_C25
        %else
            dq S1_r
        %endif
        dq S1_r
        %if MULTIRETRIG_ON
            dq S1_C27
        %else
            dq S1_r
        %endif
        dq S1_r
        dq S1_C29
    %else
        %if MULTIRETRIG_ON
            %if SETSPEED_ON
                dq S1_C15
            %else
                dq S1_r
            %endif
            %if SETGLOBALVOLUME_ON
                dq S1_C16
            %else
                dq S1_r
            %endif
            %if GLOBALVOLSLIDE_ON
                dq S1_C17
            %else
                dq S1_r
            %endif
            dq S1_r
            dq S1_r
            dq S1_r
            %if SETENVELOPEPOS_ON
                dq S1_C21
            %else
                dq S1_r
            %endif
            dq S1_r
            dq S1_r
            dq S1_r
            %if PANSLIDE_ON
                dq S1_C25
            %else
                dq S1_r
            %endif
            dq S1_r
            dq S1_C27
        %else
            %if PANSLIDE_ON
                %if SETSPEED_ON
                    dq S1_C15
                %else
                    dq S1_r
                %endif
                %if SETGLOBALVOLUME_ON
                    dq S1_C16
                %else
                    dq S1_r
                %endif
                %if GLOBALVOLSLIDE_ON
                    dq S1_C17
                %else
                    dq S1_r
                %endif
                dq S1_r
                dq S1_r
                dq S1_r
                %if SETENVELOPEPOS_ON
                    dq S1_C21
                %else
                    dq S1_r
                %endif
                dq S1_r
                dq S1_r
                dq S1_r
                dq S1_C25
            %else
                %if SETENVELOPEPOS_ON
                    %if SETSPEED_ON
                        dq S1_C15
                    %else
                        dq S1_r
                    %endif
                    %if SETGLOBALVOLUME_ON
                        dq S1_C16
                    %else
                        dq S1_r
                    %endif
                    %if GLOBALVOLSLIDE_ON
                        dq S1_C17
                    %else
                        dq S1_r
                    %endif
                    dq S1_r
                    dq S1_r
                    dq S1_r
                    dq S1_C21
                %else
                    %if GLOBALVOLSLIDE_ON
                        %if SETSPEED_ON
                            dq S1_C15
                        %else
                            dq S1_r
                        %endif
                        %if SETGLOBALVOLUME_ON
                            dq S1_C16
                        %else
                            dq S1_r
                        %endif
                        dq S1_C17
                    %else
                        %if SETGLOBALVOLUME_ON
                            %if SETSPEED_ON
                                dq S1_C15
                            %else
                                dq S1_r
                            %endif
                            dq S1_C16
                        %else
                            %if SETSPEED_ON
                                dq S1_C15
                            %endif
                        %endif
                    %endif
                %endif
            %endif
        %endif
    %endif
%endif

%if PORTAUP_OR_DOWN_ON
S1_C1:
    jz   donote_xm_porta_end
    mov  byte  [rsi + uF_CHAN_portaupdown-2], dl
donote_xm_porta_end:
    ret
%endif
%if PORTATO_ON
S1_C3:
    jz   donote_xm_portato_end
    mov  byte  [rsi + uF_CHAN_portaspeed-2], dl
donote_xm_portato_end:
%if PORTATOVOLSLIDE_ON
    jmp  donote_xm_portavolsl_end
%else
    mov  eax, dword  [rsi + uF_CHAN_period-2]
    and  byte  [rsi + uF_CHAN_notectrl-2], NOT_FMUSIC_TRIGGER_OR_FRQ
    mov  dword  [rsi + uF_CHAN_portatarget-2], eax
    ret
%endif
%endif
%if PORTATOVOLSLIDE_ON
S1_C5:
    jz   donote_xm_portavolsl_end
    mov  byte  [rsi + uF_CHAN_volslide-2], dl
donote_xm_portavolsl_end:
    mov  eax, dword  [rsi + uF_CHAN_period-2]
    and  byte  [rsi + uF_CHAN_notectrl-2], NOT_FMUSIC_TRIGGER_OR_FRQ
    mov  dword  [rsi + uF_CHAN_portatarget-2], eax
    ret
%endif
%if VIBRATO_ON
S1_C4:
    shr  edx, 4
    jz   donote_vib_x_ok
    mov  byte  [rsi + uF_CHAN_vibspeed-2], dl
donote_vib_x_ok:
    test ebx, ebx
    jz   donote_vib_y_ok
    mov  byte  [rsi + uF_CHAN_vibdepth-2], bl
donote_vib_y_ok:
%if VIBRATOVOLSLIDE_ON
    xor  eax, eax
%else
    jmp  Vibrato
%endif
%endif
%if VIBRATOVOLSLIDE_ON
S1_C6:
    jz   donote_xm_vibvolsl_end
    mov  byte  [rsi + uF_CHAN_volslide-2], dl
donote_xm_vibvolsl_end:
    jmp  Vibrato
%endif
%if TREMOLO_ON
S1_C7:
    shr  edx, 4
    jz   donote_trem_x_ok
    mov  byte  [rsi + uF_CHAN_tremolospeed-2], dl
donote_trem_x_ok:
    test ebx, ebx
    jz   donote_trem_y_ok
    mov  byte  [rsi + uF_CHAN_tremolodepth-2], bl
donote_trem_y_ok:
    ret
%endif
%if SETPANPOSITION_ON
    %if PANSLIDE_ON
    %else
S1_C8:
        mov  dword  [rsi + uF_CHAN_pan-2], edx
        or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
        ret
    %endif
%endif
%if SETSAMPLEOFFSET_ON
S1_C9:
    shl  edx, 8
    jz   donote_soffset_ok
    mov  dword  [rsi + uF_CHAN_sampleoffset-2], edx
donote_soffset_ok:
    mov  r8, qword  [rbp+donote_sptr]
    mov  edx, dword  [r8 + uF_SAMP_loopstart]
    add  edx, dword  [r8 + uF_SAMP_looplen]
    mov  eax, dword  [rsi + uF_CHAN_sampleoffset-2]
    cmp  eax, edx
    mov  rcx, qword  [rsi + uF_CHAN_cptr-2]
    jb   donote_set_offset
    xor  eax, eax
    and  byte  [rsi + uF_CHAN_notectrl-2], NOT_FMUSIC_TRIGGER
    mov  dword  [rcx + FSOUND_CHANNEL_mixpos], eax
    mov  dword  [rcx + FSOUND_CHANNEL_mixposlo], eax
donote_set_offset:
    mov  dword  [rcx + FSOUND_CHANNEL_fsampleoffset], eax
    ret
%endif
%if VOLUMESLIDE_ON
S1_C10:
    jz   donote_volslide_ok
    mov  byte  [rsi + uF_CHAN_volslide-2], dl
donote_volslide_ok:
    ret
%endif
%if PATTERNJUMP_ON
S1_C11:
    mov  rax, qword  [rbp+var_mod]
    and  dword  [rax + uF_MOD_nextrow-36], 0
    mov  dword  [rax + uF_MOD_nextorder-36], edx
%if PATTERNBREAK_ON
    inc  byte  [rbp+donote_jumpflag]
donote_set_nextord:
%endif
    movzx ecx, word  [rax + uF_MOD_numorders-36]
    cmp  dword  [rax + uF_MOD_nextorder-36], ecx
    jl   donote_nextorder_ok
    and  dword  [rax + uF_MOD_nextorder-36], 0
donote_nextorder_ok:
    ret
%endif
%if PATTERNBREAK_ON
S1_C13:
    shr  edx, 4
    lea  edx, [rdx+rdx*4]
    lea  ecx, [rbx+rdx*2]
    mov  rax, qword  [rbp+var_mod]
    mov  dword  [rax + uF_MOD_nextrow-36], ecx
%if PATTERNJUMP_ON
    cmp  byte  [rbp+donote_jumpflag], 0
    jne  donote_nextorder_ok
%endif
    mov  ecx, dword  [rax + uF_MOD_order-36]
    inc  ecx
    mov  dword  [rax + uF_MOD_nextorder-36], ecx
%if PATTERNJUMP_ON
    jmp  donote_set_nextord
%else
    movzx ecx, word  [rax + uF_MOD_numorders-36]
    cmp  dword  [rax + uF_MOD_nextorder-36], ecx
    jl   donote_jump_pat
    and  dword  [rax + uF_MOD_nextorder-36], 0
donote_jump_pat:
    ret
%endif
%endif
%if SETSPEED_ON
S1_C15:
    cmp  dl, 20h
    mov  ecx, edx
    jae  donote_setbpm
    mov  rax, qword  [rbp+var_mod]
    mov  dword  [rax + uF_MOD_speed-36], ecx
    ret
donote_setbpm:
    jmp  SetBPM
%endif
%if GLOBALVOLSLIDE_ON
S1_C17:
    jz   donote_globalvsl_ok
    mov  rcx, qword  [rbp+var_mod]
    mov  byte  [rcx + uF_MOD_globalvsl-36], dl
donote_globalvsl_ok:
    ret
%endif
%if SETENVELOPEPOS_ON
S1_C21:
    test byte  [rcx + uF_INST_VOLtype], 1
    je   donote_envelope_r
    lea  rbx, [rcx + uF_INST_VOLPoints+4]
    movzx ecx, byte  [rcx + uF_INST_VOLnumpoints]
    xor  eax, eax
    cmp  dx, word  [rbx]
    jbe  donote_env_endwhile
donote_envwhile:
    cmp  eax, ecx
    je   donote_env_endwhile
    inc  eax
    cmp  dx, word  [rbx + rax*4]
    ja   donote_envwhile
donote_env_endwhile:
    mov  dword  [rsi + uF_CHAN_envvolpos-2], eax
    dec  ecx
    cmp  eax, ecx
    setnl byte  [rsi + uF_CHAN_envvolstopped-2]
    jl   donote_env_continue
    movzx eax, word  [rbx + rcx*4 - 2]
    mov  dword  [rsi + uF_CHAN_envvol-2], eax
donote_envelope_r:
    ret
donote_env_continue:
    mov  dword  [rsi + uF_CHAN_envvoltick-2], edx
    mov  ecx, dword  [rbx + rax*4 - 4]
    mov  edx, ecx
    movzx ecx, cx
    mov  dword  [rbp+donote_currtick], ecx
    mov  ecx, dword  [rbx + rax*4]
    mov  eax, ecx
    movzx ecx, cx
    xor  dx, dx
    sub  ecx, dword  [rbp+donote_currtick]
    push rdx
    jz   donote_no_tickdiff
    xor  ax, ax
    sub  eax, edx
    cdq
    idiv ecx
    xchg eax, ecx
donote_no_tickdiff:
    mov  dword  [rsi + uF_CHAN_envvoldelta-2], ecx
    mov  eax, dword  [rsi + uF_CHAN_envvoltick-2]
    sub  eax, dword  [rbp+donote_currtick]
    imul ecx
    pop  rdx
    add  eax, edx
    mov  dword  [rsi + uF_CHAN_envvolfrac-2], eax
    shr  eax, 16
    mov  dword  [rsi + uF_CHAN_envvol-2], eax
    inc  dword  [rsi + uF_CHAN_envvolpos-2]
    ret
%endif
%if PANSLIDE_ON
S1_C25:
    jz   donote_panslide_ok
    mov  byte  [rsi + uF_CHAN_panslide-2], dl
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
donote_panslide_ok:
    ret
%endif
%if MULTIRETRIG_ON
S1_C27:
    jz   donote_multiretrig_ok
    shr  edx, 4
    mov  dh, bl
    mov  word  [rsi + uF_CHAN_retrigx-2], dx
donote_multiretrig_ok:
    ret
%endif
%if TREMOR_ON
S1_C29:
    jz   donote_do_tremor
    shr  edx, 4
    mov  dh, bl
    mov  word  [rsi + uF_CHAN_tremoron-2], dx
donote_do_tremor:
    jmp  Tremor
%endif
%if EXTRAFINEPORTA_ON
S1_C33:
    shr  edx, 4
    dec  edx
    jnz  donote_paramx_n1
    test ebx, ebx
    jz   donote_paramy_z1
    mov  byte  [rsi + uF_CHAN_xtraportaup-2], bl
donote_paramy_z1:
    movzx eax, byte  [rsi + uF_CHAN_xtraportaup-2]
    sub  dword  [rsi + uF_CHAN_freq-2], eax
donote_paramx_n1:
    dec  edx
    jnz  donote_paramx_n2
    test ebx, ebx
    jz   donote_paramy_z2
    mov  byte  [rsi + uF_CHAN_xtraportadown-2], bl
donote_paramy_z2:
    movzx eax, byte  [rsi + uF_CHAN_xtraportadown-2]
    add  dword  [rsi + uF_CHAN_freq-2], eax
donote_paramx_n2:
%endif
S2_r:
    ret

S1_C14:
    shr  edx, 4
    dec  edx
%if FINEPORTAUP_ON
%else
    dec  edx
%endif
%if PATTERNDELAY_ON
    cmp  dl, 13
%else
    %if NOTEDELAY_ON
        cmp  dl, 12
    %else
        %if FINEVOLUMESLIDE_ON
            cmp  dl, 10
        %else
            %if SETPANPOSITION16_ON
                cmp  dl, 7
            %else
                %if SETTREMOLOWAVE_ON
                    cmp  dl, 6
                %else
                    %if PATTERNLOOP_ON
                        cmp  dl, 5
                    %else
                        cmp  dl, 4
                    %endif
                %endif
            %endif
        %endif
    %endif
%endif
%if FINEPORTAUP_ON
    ja   S2_r
%else
    jae  S2_r
%endif
donote_do_special:
    lea  r11, S2_TBL
    test ebx, ebx
    jmp  qword  [r11 + rdx*8]

S2_TBL:
%if FINEPORTAUP_ON
    dq S2_C1
%endif
%if FINEPORTADOWN_ON
    dq S2_C2
%else
    dq S2_r
%endif
    dq S2_r
%if SETVIBRATOWAVE_ON
    dq S2_C4
%else
    dq S2_r
%endif
%if SETFINETUNE_ON
    dq S2_C5
%else
    dq S2_r
%endif
%if PATTERNDELAY_ON
    %if PATTERNLOOP_ON
        dq S2_C6
    %else
        dq S2_r
    %endif
    %if SETTREMOLOWAVE_ON
        dq S2_C7
    %else
        dq S2_r
    %endif
    %if SETPANPOSITION16_ON
        dq S2_C8
    %else
        dq S2_r
    %endif
    dq S2_r
    %if FINEVOLUMESLIDE_ON
        dq S2_C10, S2_C11
    %else
        dq S2_r, S2_r
    %endif
    dq S2_r
    %if NOTEDELAY_ON
        dq S2_C13
    %else
        dq S2_r
    %endif
    dq S2_C14
%else
    %if NOTEDELAY_ON
        %if PATTERNLOOP_ON
            dq S2_C6
        %else
            dq S2_r
        %endif
        %if SETTREMOLOWAVE_ON
            dq S2_C7
        %else
            dq S2_r
        %endif
        %if SETPANPOSITION16_ON
            dq S2_C8
        %else
            dq S2_r
        %endif
        dq S2_r
        %if FINEVOLUMESLIDE_ON
            dq S2_C10, S2_C11
        %else
            dq S2_r, S2_r
        %endif
        dq S2_r
        dq S2_C13
    %else
        %if FINEVOLUMESLIDE_ON
            %if PATTERNLOOP_ON
                dq S2_C6
            %else
                dq S2_r
            %endif
            %if SETTREMOLOWAVE_ON
                dq S2_C7
            %else
                dq S2_r
            %endif
            %if SETPANPOSITION16_ON
                dq S2_C8
            %else
                dq S2_r
            %endif
            dq S2_r
            dq S2_C10, S2_C11
        %else
            %if SETPANPOSITION16_ON
                %if PATTERNLOOP_ON
                    dq S2_C6
                %else
                    dq S2_r
                %endif
                %if SETTREMOLOWAVE_ON
                    dq S2_C7
                %else
                    dq S2_r
                %endif
                dq S2_C8
            %else
                %if SETTREMOLOWAVE_ON
                    %if PATTERNLOOP_ON
                        dq S2_C6
                    %else
                        dq S2_r
                    %endif
                    dq S2_C7
                %else
                    %if PATTERNLOOP_ON
                        dq S2_C6
                    %endif
                %endif
            %endif
        %endif
    %endif
%endif

%if FINEPORTAUP_ON
S2_C1:
    jz   donote_finepup_ok
    mov  byte  [rsi + uF_CHAN_fineportaup-2], bl
donote_finepup_ok:
    movzx eax, byte  [rsi + uF_CHAN_fineportaup-2]
    shl  eax, 2
    sub  dword  [rsi + uF_CHAN_freq-2], eax
    ret
%endif
%if FINEPORTADOWN_ON
S2_C2:
    jz   donote_finepdown_ok
    mov  byte  [rsi + uF_CHAN_fineportadown-2], bl
donote_finepdown_ok:
    movzx eax, byte  [rsi + uF_CHAN_fineportadown-2]
    shl  eax, 2
    add  dword  [rsi + uF_CHAN_freq-2], eax
    ret
%endif
%if SETVIBRATOWAVE_ON
S2_C4:
    and  byte  [rsi + uF_CHAN_wavecontrol-2], 0F0h
    or   byte  [rsi + uF_CHAN_wavecontrol-2], bl
    ret
%endif
%if SETFINETUNE_ON
S2_C5:
    mov  rax, qword  [rbp+donote_sptr]
    mov  byte  [rax + uF_SAMP_finetune], bl
    ret
%endif
%if PATTERNLOOP_ON
S2_C6:
    jnz  donote_not_paramy
    mov  rax, qword  [rbp+var_mod]
    mov  eax, dword  [rax + uF_MOD_row-36]
    mov  dword  [rsi + uF_CHAN_patlooprow-2], eax
    ret
donote_not_paramy:
    mov  cl, byte  [rsi + uF_CHAN_patloopno-2]
    dec  cl
    jns  donote_patloopno_ok
    mov  ecx, ebx
donote_patloopno_ok:
    mov  byte  [rsi + uF_CHAN_patloopno-2], cl
    jz   donote_patloopno_end
    mov  eax, dword  [rsi + uF_CHAN_patlooprow-2]
    mov  rcx, qword  [rbp+var_mod]
    mov  dword  [rcx + uF_MOD_nextrow-36], eax
donote_patloopno_end:
    ret
%endif
%if SETTREMOLOWAVE_ON
S2_C7:
    and  byte  [rsi + uF_CHAN_wavecontrol-2], 0Fh
    shl  ebx, 4
    or   byte  [rsi + uF_CHAN_wavecontrol-2], bl
    ret
%endif
%if SETPANPOSITION16_ON
S2_C8:
    shl  ebx, 4
    mov  dword  [rsi + uF_CHAN_pan-2], ebx
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
    ret
%endif
%if FINEVOLUMESLIDE_ON
S2_C10:
    neg  ebx
S2_C11:
    jz   donote_finevols_ok
    mov  byte  [rsi + uF_CHAN_finevslup-2], bl
donote_finevols_ok:
    movsx eax, byte  [rsi + uF_CHAN_finevslup-2]
    sub  dword  [rsi + uF_CHAN_volume-2], eax
    ret
%endif
%if NOTEDELAY_ON
S2_C13:
    mov  eax, dword  [rbp+donote_oldfreq]
    mov  edx, dword  [rbp+donote_currtick]
    mov  dword  [rsi + uF_CHAN_freq-2], eax
    mov  eax, dword  [rbp+donote_oldpan]
    mov  dword  [rsi + uF_CHAN_pan-2], eax
    mov  byte  [rsi + uF_CHAN_notectrl-2], 0
%if SETVOLUME_ON
%else
    mov  dword  [rsi + uF_CHAN_volume-2], edx
    ret
%endif
%endif
%if SETVOLUME_ON
S1_C12:
    mov  dword  [rsi + uF_CHAN_volume-2], edx
    ret
%endif
%if PATTERNDELAY_ON
S2_C14:
    mov  rcx, qword  [rbp+var_mod]
    imul ebx, dword  [rcx + uF_MOD_speed-36]
    mov  dword  [rcx + uF_MOD_patterndelay-36], ebx
    ret
%endif

; ------------------------------------------------------------------
; Generated from src/core_eff64.inc by tools/masm2nasm.py (nasm) -- do not edit.
; ------------------------------------------------------------------
; CORE_EFF64.INC
; --------------
; uFMOD x64 port: per-tick effects (DoEffs), S3/S4 handlers and DoFlags.

DoEffs:
; RSI = &_mod+36
; ECX = pattern array base
var_mod        EQU -8; QWORD
doeff_current  EQU -16; QWORD

    push rbx
    push rsi
    push rdi
    push r12
    push r13
    push r14
    push rbp
    mov  rbp, rsp
    sub  rsp, 64

    mov  r12, rsi
    mov  qword  [rbp+var_mod], rsi

    mov  eax, dword  [rsi + uF_MOD_order-36]
    movzx ebx, byte  [rsi + rax + uF_MOD_orderlist-36]
    mov  eax, dword  [rsi + uF_MOD_row-36]
    mul  dword  [rsi + uF_MOD_numchannels-36]
    imul ebx, uF_PAT_size
    mov  rdx, qword  [rcx + rbx + uF_PAT_data]
    lea  rax, [rax+rax*4]
    test rdx, rdx
    jz   doeff_R
    add  rax, rdx
    mov  qword  [rbp+doeff_current], rax

    mov  eax, dword  [rsi + uF_MOD_numchannels-36]
    imul eax, uF_CHAN_size
    test eax, eax
    jz   doeff_R
    mov  r13, qword  [rsi + uF_MOD_uFMOD_Ch-36]
    add  r13, 2
    lea  r14, [r13 + rax]
    mov  rsi, r13

doeff_for_channels:
    movzx edi, byte  [rsi + uF_CHAN_inst-2]
    mov  rdx, qword  [rbp+var_mod]
    imul edi, uF_INST_size
    movzx eax, byte  [rsi + uF_CHAN_note-2]
    add  rdi, qword  [rdx + uF_MOD_instrument-36]
    mov  al, byte  [rdi + rax + uF_INST_keymap]
    cmp  al, 16
    jae  doeff_set_sptr
    mov  rdx, qword  [rdi + rax*8 + uF_INST_sample]
doeff_set_sptr:
    test rdx, rdx
    jnz  doeff_valid_sptr
    lea  rdx, DummySamp
doeff_valid_sptr:
    xor  ebx, ebx
%if INSTRUMENTVIBRATO_ON
    push rdi; iptr
%endif
    push rdx; sptr
    mov  dword  [rsi + uF_CHAN_voldelta-2], ebx
    mov  dword  [rsi + uF_CHAN_freqdelta-2], ebx
    mov  byte  [rsi + uF_CHAN_notectrl-2], bl
    ; PROCESS ENVELOPES
%if VOLUMEENVELOPE_ON
    test byte  [rdi + uF_INST_VOLtype], 1
    je   doeff_no_voltype
    mov  al, FMUSIC_VOLUME
    mov  rcx, rdi
    call Envelope
doeff_no_voltype:
%endif
%if PANENVELOPE_ON
    test byte  [rdi + uF_INST_PANtype], 1
    je   doeff_no_pantype
    mov  al, FMUSIC_PAN
    mov  rcx, rdi
    call Envelope
doeff_no_pantype:
%endif
    ; PROCESS VOLUME FADEOUT
    cmp  byte  [rsi + uF_CHAN_keyoff-2], bl
    je   doeff_fadevol_ok
    movzx eax, word  [rdi + uF_INST_VOLfade]
    sub  dword  [rsi + uF_CHAN_fadeoutvol-2], eax
    jns  doeff_fadevol_ns
    mov  dword  [rsi + uF_CHAN_fadeoutvol-2], ebx
doeff_fadevol_ns:
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
doeff_fadevol_ok:
%if VOLUMEBYTE_ON
    mov  rax, qword  [rbp+doeff_current]
    movzx eax, byte  [rax + uF_NOTE_uvolume]
    mov  ecx, eax
    shr  eax, 4
    and  cl, 0Fh
    sub  al, 6
    jz   doeff_case_vol6
    dec  eax
    jz   doeff_case_vol7
%if VIBRATO_ON
    sub  al, 4
    jz   doeff_case_volB
    dec  eax
    dec  eax
%else
    sub  al, 6
%endif
    jz   doeff_case_volD
    dec  eax
%if PORTATO_ON
    jz   doeff_case_volE
    dec  eax
    jnz  doeff_volbyte_end
    call Portamento
    jmp  doeff_volbyte_end
%else
    jnz  doeff_volbyte_end
%endif
doeff_case_volE:
    neg  ecx
doeff_case_volD:
    sub  dword  [rsi + uF_CHAN_pan-2], ecx
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
    jmp  doeff_volbyte_end
%if VIBRATO_ON
doeff_case_volB:
    mov  byte  [rsi + uF_CHAN_vibdepth-2], cl
    call Vibrato
    jmp  doeff_volbyte_end
%endif
doeff_case_vol6:
    neg  ecx
doeff_case_vol7:
    add  dword  [rsi + uF_CHAN_volume-2], ecx
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
doeff_volbyte_end:
%endif
    mov  rdx, qword  [rbp+doeff_current]
    movzx ebx, byte  [rdx + uF_NOTE_eparam]
    mov  ecx, ebx
    and  ebx, 0Fh
    movzx eax, byte  [rdx + uF_NOTE_effect]
    shr  cl, 4
%if ARPEGGIO_ON
%else
    dec  eax
%endif
%if TREMOR_ON
    cmp  al, 29
%else
    %if MULTIRETRIG_ON
        cmp  al, 27
    %else
        %if PANSLIDE_ON
            cmp  al, 25
        %else
            %if GLOBALVOLSLIDE_ON
                cmp  al, 17
            %else
                %if RETRIG_ON
                    cmp  al, 14
                %else
                    %if NOTECUT_ON
                        cmp  al, 14
                    %else
                        %if NOTEDELAY_ON
                            cmp  al, 14
                        %else
                            cmp  al, 10
                        %endif
                    %endif
                %endif
            %endif
        %endif
    %endif
%endif
%if ARPEGGIO_ON
    ja   doeff_s3_brk
%else
    jae  doeff_s3_brk
%endif
    lea  r10, S3_TBL
    call qword  [r10 + rax*8]
doeff_s3_brk:
    call DoFlags
    add  rsi, uF_CHAN_size
    add  qword  [rbp+doeff_current], uF_NOTE_size
    cmp  rsi, r14
    jl   doeff_for_channels

doeff_R:
    leave
    pop  r14
    pop  r13
    pop  r12
    pop  rdi
    pop  rsi
    pop  rbx
    ret

S3_r:
    ret

S3_TBL:
%if ARPEGGIO_ON
    dq S3_C0
%endif
%if PORTAUP_ON
    dq S3_C1
%else
    dq S3_r
%endif
%if PORTADOWN_ON
    dq S3_C2
%else
    dq S3_r
%endif
%if PORTATO_ON
    dq Portamento
%else
    dq S3_r
%endif
%if VIBRATO_ON
    dq Vibrato
%else
    dq S3_r
%endif
%if PORTATOVOLSLIDE_ON
    dq S3_C5
%else
    dq S3_r
%endif
%if VIBRATOVOLSLIDE_ON
    dq S3_C6
%else
    dq S3_r
%endif
%if TREMOLO_ON
    dq Tremolo
%else
    dq S3_r
%endif
    dq S3_r
    dq S3_r
%if VOLUMESLIDE_ON
    dq S3_C10
%else
    dq S3_r
%endif
%if TREMOR_ON
    dq S3_r
    dq S3_r
    dq S3_r
    dq S3_C14
    dq S3_r
    dq S3_r
    %if GLOBALVOLSLIDE_ON
        dq S3_C17
    %else
        dq S3_r
    %endif
    dq S3_r
    dq S3_r
    dq S3_r
    dq S3_r
    dq S3_r
    dq S3_r
    dq S3_r
    %if PANSLIDE_ON
        dq S3_C25
    %else
        dq S3_r
    %endif
    dq S3_r
    %if MULTIRETRIG_ON
        dq S3_C27
    %else
        dq S3_r
    %endif
    dq S3_r
    dq Tremor
%else
    %if MULTIRETRIG_ON
        dq S3_r
        dq S3_r
        dq S3_r
        dq S3_C14
        dq S3_r
        dq S3_r
        %if GLOBALVOLSLIDE_ON
            dq S3_C17
        %else
            dq S3_r
        %endif
        dq S3_r
        dq S3_r
        dq S3_r
        dq S3_r
        dq S3_r
        dq S3_r
        dq S3_r
        %if PANSLIDE_ON
            dq S3_C25
        %else
            dq S3_r
        %endif
        dq S3_r
        dq S3_C27
    %else
        %if PANSLIDE_ON
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_C14
            dq S3_r
            dq S3_r
            %if GLOBALVOLSLIDE_ON
                dq S3_C17
            %else
                dq S3_r
            %endif
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_C25
        %else
            %if GLOBALVOLSLIDE_ON
                dq S3_r
                dq S3_r
                dq S3_r
                dq S3_C14
                dq S3_r
                dq S3_r
                dq S3_C17
            %else
                %if RETRIG_ON
                    dq S3_r
                    dq S3_r
                    dq S3_r
                    dq S3_C14
                %else
                    %if NOTECUT_ON
                        dq S3_r
                        dq S3_r
                        dq S3_r
                        dq S3_C14
                    %else
                        %if NOTEDELAY_ON
                            dq S3_r
                            dq S3_r
                            dq S3_r
                            dq S3_C14
                        %endif
                    %endif
                %endif
            %endif
        %endif
    %endif
%endif

%if VIBRATOVOLSLIDE_ON
S3_C6:
    call Vibrato
%if VOLUMESLIDE_ON
    %if PORTATOVOLSLIDE_ON
        jmp  S3_C10
    %endif
%else
    mov  cl, byte  [rsi + uF_CHAN_volslide-2]
    mov  eax, ecx
    and  eax, 0Fh
    shr  ecx, 4
    jz   doeff_volslide_ok
    xchg eax, ecx
    neg  eax
doeff_volslide_ok:
    sub  dword  [rsi + uF_CHAN_volume-2], eax
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    ret
%endif
%endif
%if PORTATOVOLSLIDE_ON
S3_C5:
    call Portamento
%if VOLUMESLIDE_ON
    xor  ecx, ecx
%else
    movzx ecx, byte  [rsi + uF_CHAN_volslide-2]
    mov  eax, ecx
    and  eax, 0Fh
    shr  ecx, 4
    jz   doeff_volslide_ok2
    xchg eax, ecx
    neg  eax
doeff_volslide_ok2:
    sub  dword  [rsi + uF_CHAN_volume-2], eax
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    ret
%endif
%endif
%if VOLUMESLIDE_ON
S3_C10:
    mov  cl, byte  [rsi + uF_CHAN_volslide-2]
    mov  eax, ecx
    and  eax, 0Fh
    shr  ecx, 4
    jz   doeff_volslide_ok3
    xchg eax, ecx
    neg  eax
doeff_volslide_ok3:
    sub  dword  [rsi + uF_CHAN_volume-2], eax
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    ret
%endif
%if PORTADOWN_ON
S3_C2:
    mov  al, byte  [rsi + uF_CHAN_portaupdown-2]
DoFreqSlide:
    mov  ecx, dword  [rsi + uF_CHAN_freq-2]
    lea  ecx, [rcx+rax*4]
    cmp  ecx, 1
    jge  DoFreqSlide_ok
    mov  ecx, 1
DoFreqSlide_ok:
    mov  dword  [rsi + uF_CHAN_freq-2], ecx
    and  dword  [rsi + uF_CHAN_freqdelta-2], 0
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_FREQ
    ret
%endif
%if PORTAUP_ON
S3_C1:
    mov  al, byte  [rsi + uF_CHAN_portaupdown-2]
%if PORTADOWN_ON
    neg  eax
    jmp  DoFreqSlide
%else
    shl  eax, 2
    mov  ecx, dword  [rsi + uF_CHAN_freq-2]
    sub  ecx, eax
    cmp  ecx, 1
    jge  DoFreqSlide_ok
    mov  ecx, 1
DoFreqSlide_ok:
    mov  dword  [rsi + uF_CHAN_freq-2], ecx
    and  dword  [rsi + uF_CHAN_freqdelta-2], 0
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_FREQ
    ret
%endif
%endif
%if ARPEGGIO_ON
S3_C0:
    cmp  byte  [rdx + uF_NOTE_eparam], ch
    jbe  doeff_arpeggio_ok
    mov  rax, qword  [rbp+var_mod]
    mov  eax, dword  [rax + uF_MOD_tick-36]
    mov  edi, 3
    cdq
    idiv edi
    dec  edx
    jz   doeff_arpeg_c1
    dec  edx
    jne  doeffs_enable_freq
    mov  ecx, ebx
doeff_arpeg_c1:
    mov  rax, qword  [rbp+var_mod]
    test byte  [rax + uF_MOD_flags-36], 1
    je   doeffs_flagsn1
doeffs_arpeggio_freqd:
    shl  ecx, 6
    mov  dword  [rsi + uF_CHAN_freqdelta-2], ecx
%if AMIGAPERIODS_ON
    jmp  doeffs_enable_freq
%endif
doeffs_flagsn1:
%if AMIGAPERIODS_ON
    movzx eax, byte  [rsi + uF_CHAN_realnote-2]
    mov  edi, eax
    add  eax, ecx
    mov  rcx, qword  [rsp+8]; [sptr]
    call AmigaPeriod
    xchg eax, edi
    mov  rcx, qword  [rsp+8]; [sptr]
    call AmigaPeriod
    sub  edi, eax
    mov  dword  [rsi + uF_CHAN_freqdelta-2], edi
%endif
doeffs_enable_freq:
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_FREQ
doeff_arpeggio_ok:
    ret
%endif
%if MULTIRETRIG_ON
S3_C27:
    mov  cl, byte  [rsi + uF_CHAN_retrigy-2]
    test ecx, ecx
    jz   doeff_multiretrig_ok2
    mov  rax, qword  [rbp+var_mod]
    mov  eax, dword  [rax + uF_MOD_tick-36]
    cdq
    idiv ecx
    test edx, edx
    jnz  doeff_multiretrig_ok2
    mov  cl, byte  [rsi + uF_CHAN_retrigx-2]
    and  ecx, 0Fh
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_TRIGGER
    dec  ecx
    mov  eax, dword  [rsi + uF_CHAN_volume-2]
    js   doeff_multiretrig_ok2
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    lea  r11, S4_TBL
    call qword  [r11 + rcx*8]
    mov  dword  [rsi + uF_CHAN_volume-2], eax
S4_C2:
    dec  eax
S4_C1:
    dec  eax
doeff_multiretrig_ok2:
    ret
S4_C5:
    sub  eax, 8
S4_C4:
    sub  eax, 4
S4_C3:
    sub  eax, 4
    ret
S4_C6:
    shl  eax, 1
    mov  ecx, 3
    cdq
    idiv ecx
    ret
S4_C14:
    lea  eax, [rax+rax*2]
S4_C7:
    sar  eax, 1
    ret
S4_C10:
    inc  eax
S4_C9:
    inc  eax
    ret
S4_C13:
    add  eax, 8
S4_C12:
    add  eax, 4
S4_C11:
    add  eax, 4
    ret
S4_C15:
    shl  eax, 1
S4_r:
    ret
S4_TBL:
    dq S4_C1, S4_C2, S4_C3, S4_C4, S4_C5, S4_C6, S4_C7, S4_r
    dq S4_C9, S4_C10, S4_C11, S4_C12, S4_C13, S4_C14, S4_C15
%endif
%if PANSLIDE_ON
S3_C25:
    mov  cl, byte  [rsi + uF_CHAN_panslide-2]
    mov  eax, ecx
    and  eax, 0Fh
    mov  edx, dword  [rsi + uF_CHAN_pan-2]
    shr  ecx, 4
    jnz  doeff_pan_slide_right
    sub  edx, eax
    jns  doeff_panslide_ok
    mov  edx, ecx
    jmp  doeff_panslide_ok
doeff_pan_slide_right:
    add  ecx, edx
    cdq
    dec  dl
    cmp  ecx, edx
    jg   doeff_panslide_ok
    mov  edx, ecx
doeff_panslide_ok:
%if SETPANPOSITION_ON
S1_C8:
%endif
    mov  dword  [rsi + uF_CHAN_pan-2], edx
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
    ret
%endif
%if GLOBALVOLSLIDE_ON
S3_C17:
    mov  rcx, qword  [rbp+var_mod]
    mov  edx, dword  [rcx + uF_MOD_globalvolume-36]
    mov  al, byte  [rcx + uF_MOD_globalvsl-36]
    test al, 0F0h
    jnz  doeff_gvsl_slide_up
    and  eax, 0Fh
    neg  eax
    jmp  set_global_vol
doeff_gvsl_slide_up:
    shr  eax, 4
set_global_vol:
    add  edx, eax
%if SETGLOBALVOLUME_ON
%else
    mov  dword  [rcx + uF_MOD_globalvolume-36], edx
    ret
%endif
%endif
%if SETGLOBALVOLUME_ON
S1_C16:
    mov  rcx, qword  [rbp+var_mod]
    mov  dword  [rcx + uF_MOD_globalvolume-36], edx
    ret
%endif
S3_C14:
%if RETRIG_ON
    cmp  cl, FMUSIC_XM_RETRIG
    je   doeff_do_retrig
%endif
%if NOTECUT_ON
    sub  cl, FMUSIC_XM_NOTECUT
    jz   doeff_do_notecut
%endif
%if NOTEDELAY_ON
    %if NOTECUT_ON
        dec  cl
    %else
        cmp  cl, FMUSIC_XM_NOTEDELAY
    %endif
    jne  doeff_special_r
    mov  rcx, qword  [rbp+var_mod]
    xor  eax, eax
    cmp  dword  [rcx + uF_MOD_tick-36], ebx
    jne  doeff_notectrl_z
    mov  rdx, qword  [rsp+8]; [sptr]
    mov  dword  [rsi + uF_CHAN_fadeoutvol-2], 65536
    movzx edx, byte  [rdx + uF_SAMP_defvol]
    lea  ecx, [rax+9]
    mov  dword  [rsi + uF_CHAN_volume-2], edx
    mov  edx, dword  [rsi + uF_CHAN_envvol-2]
    lea  rdi, [rsi + uF_CHAN_envvoltick-2]
    cmp  ecx, edx
    sbb  edx, edx
    and  edx, 64
    mov  dword  [rsi + uF_CHAN_envvol-2], edx
    rep  stosd
    mov  cl, byte  [rsi + uF_CHAN_wavecontrol-2]
    cmp  cl, 4Fh
    jge  z2_tremolopos_ok
    mov  byte  [rsi + uF_CHAN_tremolopos-2], al
z2_tremolopos_ok:
    test cl, 0Ch
    jnz  z2_vibpos_ok
    mov  byte  [rsi + uF_CHAN_vibpos-2], al
z2_vibpos_ok:
    mov  eax, dword  [rsi + uF_CHAN_period-2]
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOL_OR_FREQ_OR_TR
    mov  dword  [rsi + uF_CHAN_freq-2], eax
%if VOLUMEBYTE_ON
    mov  rax, qword  [rbp+doeff_current]
    movzx edx, byte  [rax + uF_NOTE_uvolume]
    jmp  VolByte
%else
    ret
%endif
doeff_notectrl_z:
    mov  byte  [rsi + uF_CHAN_notectrl-2], al
doeff_special_r:
%endif
    ret
%if NOTECUT_ON
doeff_do_notecut:
    mov  rcx, qword  [rbp+var_mod]
    cmp  dword  [rcx + uF_MOD_tick-36], ebx
    jne  doeff_notecut_ok
    and  dword  [rsi + uF_CHAN_volume-2], 0
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
doeff_notecut_ok:
    ret
%endif
%if RETRIG_ON
doeff_do_retrig:
    test ebx, ebx
    jz   doeff_retrig_ok
    mov  rax, qword  [rbp+var_mod]
    mov  eax, dword  [rax + uF_MOD_tick-36]
    cdq
    idiv ebx
    test edx, edx
    jne  doeff_retrig_ok
    or   byte  [rsi + uF_CHAN_notectrl-2], FMUSIC_VOL_OR_FREQ_OR_TR
doeff_retrig_ok:
    ret
%endif

; DESCRIPTION: process sample flags
DoFlags:
; RSI = cptr+2
; [rsp+8]  = sptr                (pushed by caller)
; [rsp+16] = iptr (if enabled)   (pushed by caller)
; The caller pushes two qwords (sptr, iptr) when instrument vibrato is
; enabled, otherwise one (sptr).  Use a single expression instead of
; if/else: FASM processes EQU directives in both branches and takes the
; last definition, which would make flags_sptr always 16.
flags_sptr EQU 16 + 8*INSTRUMENTVIBRATO_ON
flags_iptr EQU 24 + 8*INSTRUMENTVIBRATO_ON
    mov  rbx, rsi
    push rsi
    push rdi
%if INSTRUMENTVIBRATO_ON
    ; instrument vibrato gets added to previous freqdeltas
    mov  rsi, qword  [rsp+flags_iptr]
    xor  eax, eax
    movzx edx, byte  [rsi + uF_INST_VIBtype]
    lea  rdi, [rbx + uF_CHAN_ivibpos-2]
    dec  edx
    js   ivib_case_0
    mov  al, 128
    jz   ivib_case_1
    dec  edx
    jz   ivib_case_2
    mov  dl, -128
    sub  edx, dword  [rdi]
trim:
    movzx edx, dl
    sub  eax, edx
    sar  eax, 1
    jmp  ivib_end_switch
ivib_case_2:
    mov  edx, dword  [rdi]
    sub  edx, eax
    jmp  trim
ivib_case_1:
    cmp  dword  [rdi], eax
    sbb  edx, edx
    and  edx, eax
    lea  eax, [rdx-64]
    jmp  ivib_end_switch
ivib_case_0:
    mov  ecx, dword  [rdi]
    mov  edx, ecx
    and  ecx, 7Fh
    cmp  ecx, 65
    adc  eax, -1
    xor  ecx, eax
    and  eax, 129
    add  ecx, eax
    shr  edx, 8
    lea  r10, sin64
    movzx eax, byte  [r10+rcx]
    sbb  edx, edx
    xor  eax, edx
    sub  eax, edx
ivib_end_switch:
    movzx edx, byte  [rsi + uF_INST_iVIBdepth]
    imul edx, eax
    movzx eax, byte  [rsi + uF_INST_VIBsweep]
    test eax, eax
    jz   sweep_ok
    mov  r8d, eax; VIBsweep
    mov  eax, dword  [rbx + uF_CHAN_ivibsweeppos-2]
    imul edx
    idiv r8d; eax=quotient, edx=remainder
    mov  r9d, eax; quotient
    mov  eax, r8d; eax = VIBsweep
    mov  edx, r9d; edx = quotient
sweep_ok:
    sar  edx, 6
    add  dword  [rbx + uF_CHAN_freqdelta-2], edx
    mov  edx, dword  [rbx + uF_CHAN_ivibsweeppos-2]
    inc  edx
    cmp  edx, eax
    jle  sweeppos_ok
    xchg eax, edx
sweeppos_ok:
    movzx eax, byte  [rsi + uF_INST_VIBrate]
    add  eax, dword  [rdi]
    mov  dword  [rbx + uF_CHAN_ivibsweeppos-2], edx
    neg  ah
    or   byte  [rbx + uF_CHAN_notectrl-2], FMUSIC_FREQ
    neg  ah
    sbb  ah, 0
    mov  dword  [rdi], eax
%endif
    mov  rsi, qword  [rbx + uF_CHAN_cptr-2]
    test byte  [rbx + uF_CHAN_notectrl-2], FMUSIC_TRIGGER
    jz   no_trig
    ; TRIGGER: allocate a channel
    cmp  qword  [rsi + FSOUND_CHANNEL_fsptr], 0
    jz   no_swap
    ; swap between the two channel slots of this pair
    mov  rcx, rsi
    sub  rcx, qword  [_mod + uF_MOD_Channels]
    mov  rax, rcx
    xor  edx, edx
    mov  r8d, FSOUND_CHANNEL_size*2
    div  r8
    mov  rdi, rsi
    test rdx, rdx
    jz   swap_second
    sub  rdi, FSOUND_CHANNEL_size
    jmp  swap_ready
swap_second:
    add  rdi, FSOUND_CHANNEL_size
swap_ready:
    push rdi
    mov  ecx, FSOUND_CHANNEL_fsptr/4
    mov  qword  [rbx + uF_CHAN_cptr-2], rdi
    rep  movsd
    ; ramp out the old channel
    mov  dword  [rsi + FSOUND_CHANNEL_actualvolume - FSOUND_CHANNEL_fsptr], ecx
    mov  dword  [rsi + FSOUND_CHANNEL_leftvolume - FSOUND_CHANNEL_fsptr], ecx
    mov  dword  [rsi + FSOUND_CHANNEL_rightvolume - FSOUND_CHANNEL_fsptr], ecx
    pop  rsi
no_swap:
    lea  rdi, [rsi + FSOUND_CHANNEL_fsptr]
    mov  rax, qword  [rsp+flags_sptr]
    stosq; fsptr
    xor  eax, eax
    mov  edx, dword  [rsi + FSOUND_CHANNEL_fsampleoffset]
    stosd; mixposlo
    stosd; ramp_leftvolume
    stosd; ramp_rightvolume
    stosd; ramp_count, speeddir
    mov  dword  [rsi + FSOUND_CHANNEL_fsampleoffset], eax
    mov  dword  [rsi + FSOUND_CHANNEL_mixpos], edx
no_trig:
    xor  ecx, ecx
    dec  cl; ecx = 255
    test byte  [rbx + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    jz   no_volume
    mov  eax, dword  [rbx + uF_CHAN_volume-2]
    add  eax, dword  [rbx + uF_CHAN_voldelta-2]
    mov  edx, eax
    shl  eax, 8
    sub  eax, edx
%if GLOBALVOL_ON
    imul dword  [_mod + uF_MOD_globalvolume]
%else
    shl  eax, 6
    cdq
%endif
    not  edx
    and  eax, edx
    cmp  eax, 0FF000h
    jle  vol_upper_bound_ok
    mov  eax, 0FF000h
vol_upper_bound_ok:
    mul  dword  [rbx + uF_CHAN_envvol-2]
    mul  dword  [rbx + uF_CHAN_fadeoutvol-2]
    shr  edx, 3
    mov  eax, dword  [rsi + FSOUND_CHANNEL_actualpan]
    mov  dword  [rsi + FSOUND_CHANNEL_actualvolume], edx
    mov  edi, edx
    imul edx
    idiv ecx
    mov  dword  [rsi + FSOUND_CHANNEL_leftvolume], eax
    mov  eax, ecx
    sub  eax, dword  [rsi + FSOUND_CHANNEL_actualpan]
    imul edi
    idiv ecx
    mov  dword  [rsi + FSOUND_CHANNEL_rightvolume], eax
no_volume:
    test byte  [rbx + uF_CHAN_notectrl-2], FMUSIC_PAN
    jz   no_pan
    mov  edi, 128
    mov  eax, dword  [rbx + uF_CHAN_pan-2]
    sub  eax, edi
    cdq
    xor  eax, edx
    sub  eax, edx
    sub  edi, eax
    mov  eax, dword  [rbx + uF_CHAN_envpan-2]
    sar  edi, 5
    sub  eax, 32
    imul edi
    add  eax, dword  [rbx + uF_CHAN_pan-2]
    cdq
    not  edx
    and  eax, edx
    mov  edi, dword  [rsi]
    cmp  eax, ecx
    mov  edx, ecx
    xchg eax, edi
    jae  pan_ae255
    imul edi
    idiv ecx
    mov  edx, edi
pan_ae255:
    xchg eax, edx
    mov  dword  [rsi + FSOUND_CHANNEL_actualpan], eax
    mov  dword  [rsi + FSOUND_CHANNEL_leftvolume], edx
    not  al
    imul dword  [rsi]
    idiv ecx
    mov  dword  [rsi + FSOUND_CHANNEL_rightvolume], eax
no_pan:
    test byte  [rbx + uF_CHAN_notectrl-2], FMUSIC_FREQ
    jz   no_freq
    mov  ecx, dword  [rbx + uF_CHAN_freq-2]
    xor  edx, edx
    add  ecx, dword  [rbx + uF_CHAN_freqdelta-2]
    lea  eax, [rdx+40]
    jle  freq_bounds_ok
    test byte  [_mod + uF_MOD_flags], 1
    jnz  modflags_n1
    mov  eax, 0DA7790h
    div  ecx
    xor  edx, edx
    jmp  freq_bounds_ok
modflags_n1:
    mov  eax, 4608
    sub  eax, dword  [rbx + uF_CHAN_freq-2]
    add  eax, dword  [rbx + uF_CHAN_freqdelta-2]
    push rax
    fild dword  [rsp]
    fmul dword  [f0_0013]
    fld  st0
    frndint
    fsub st1, st0
    fxch st1
    f2xm1
    fld1
    faddp st1, st0
    fscale
    fstp st1
    fmul dword  [f8363_0]
    fistp dword  [rsp]
    pop  rax
freq_bounds_ok:
    mov  ebx, FSOUND_MixRate
    div  ebx
    mov  dword  [rsi + FSOUND_CHANNEL_speedhi], eax
    div  ebx
    mov  dword  [rsi + FSOUND_CHANNEL_speedlo], eax
no_freq:
    pop  rdi
    pop  rsi
%if INSTRUMENTVIBRATO_ON
    ret  16
%else
    ret  8
%endif
