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
    mov  r13, rdx                    ; mix buffer start (informational)
    mov  rcx, qword ptr [r12 + uF_MOD_Channels - 36]

loop_ch:
    mov  r15, qword ptr [rcx + FSOUND_CHANNEL_fsptr]
    test r15, r15                    ; if(!fsptr) skip this channel
    jz   MixExit_1

    mov  r14, r13                    ; current mix buffer pointer
    mov  r10d, edi                   ; save remaining output length
    mov  ebx, dword ptr [rcx + FSOUND_CHANNEL_mixpos]

CalculateLoopCount:
    cmp  byte ptr [rcx + FSOUND_CHANNEL_speeddir], 0
    mov  rsi, r15                    ; sample pointer
    mov  edx, dword ptr [rsi + uF_SAMP_loopstart]
    mov  eax, dword ptr [rcx + FSOUND_CHANNEL_mixposlo]
    jne  samplesleftbackwards
    ; samples left from mixpos to loop end
    add  edx, dword ptr [rsi + uF_SAMP_looplen]
    sub  edx, ebx
    ja   submixpos
    mov  edx, dword ptr [rsi + uF_SAMP__length]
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
    mov  ebp, dword ptr [rcx + FSOUND_CHANNEL_speedlo]
    shrd eax, edx, 5
    mov  ebx, dword ptr [rcx + FSOUND_CHANNEL_speedhi]
    shr  edx, 5
    shrd ebp, ebx, 5
    jnz  speedok
    mov  ebp, FREQ_40HZ_p
    mov  dword ptr [rcx + FSOUND_CHANNEL_speedlo], FREQ_40HZ_f
speedok:
    div  ebp
    xor  ebp, ebp
    neg  edx
    adc  eax, ebp
    jz   DoOutputbuffEnd
    cmp  eax, edi
    ; flag whether the output buffer end is reached first
    seta byte ptr [mix_endflag]
    jae  staywithoutputbuffend
    xchg eax, edi
staywithoutputbuffend:
IF RAMP_NONE
ELSE
    movzx eax, word ptr [rcx + FSOUND_CHANNEL_ramp_count]
ENDIF
    mov  edx, dword ptr [rcx + FSOUND_CHANNEL_leftvolume]
    mov  ebp, dword ptr [rcx + FSOUND_CHANNEL_rightvolume]
IF RAMP_NONE
    mov  dword ptr [rcx + FSOUND_CHANNEL_ramp_leftvolume], edx
    mov  dword ptr [rcx + FSOUND_CHANNEL_ramp_rightvolume], ebp
ELSE
    shl  ebp, 16
    or   ebp, edx
    test eax, eax
    mov  dword ptr [mix_count_before], edi
    jz   volumerampstart
    cmp  ebp, dword ptr [rcx + FSOUND_CHANNEL_ramp_LR_target]
    je   volumerampclamp
volumerampstart:
    mov  dword ptr [rcx + FSOUND_CHANNEL_ramp_LR_target], ebp
    shl  edx, volumeramps_pow
    xor  bp, bp
    sub  edx, dword ptr [rcx + FSOUND_CHANNEL_ramp_leftvolume]
    xor  eax, eax
    sar  edx, volumeramps_pow
    mov  dword ptr [rcx + FSOUND_CHANNEL_ramp_leftspeed], edx
    jz   novolumerampL
    mov  al, volumerampsteps
novolumerampL:
    shr  ebp, 16-volumeramps_pow
    sub  ebp, dword ptr [rcx + FSOUND_CHANNEL_ramp_rightvolume]
    sar  ebp, volumeramps_pow
    mov  dword ptr [rcx + FSOUND_CHANNEL_ramp_rightspeed], ebp
    jz   novolumerampR
    mov  al, volumerampsteps
novolumerampR:
    test eax, eax
    mov  word ptr [rcx + FSOUND_CHANNEL_ramp_count], ax
    jz   volumerampend
volumerampclamp:
    cmp  edi, eax
    jbe  volumerampend
    mov  edi, eax
volumerampend:
    mov  eax, dword ptr [rcx + FSOUND_CHANNEL_ramp_leftspeed]
    mov  dword ptr [mix_ramp_left], eax
    mov  eax, dword ptr [rcx + FSOUND_CHANNEL_ramp_rightspeed]
    mov  dword ptr [mix_ramp_right], eax
ENDIF
    mov  dword ptr [mix_count], edi

    ; set up inner loop registers
    mov  ebx, dword ptr [rcx + FSOUND_CHANNEL_mixpos]
    lea  rbx, [rsi + rbx*2 + uF_SAMP_buff]
    cmp  byte ptr [rcx + FSOUND_CHANNEL_speeddir], 0
    mov  rsi, r14                    ; current mix buffer
    mov  edx, dword ptr [rcx + FSOUND_CHANNEL_speedhi]
    mov  ebp, dword ptr [rcx + FSOUND_CHANNEL_speedlo]
    je   MixLoop16
    ; neg edx:ebp
    neg  ebp
    not  edx
    sbb  edx, -1
    align 4
MixLoop16:
    push rdi
    push rdx
    movsx edi, word ptr [rbx]
    movsx eax, word ptr [rbx+2]
    mov  edx, dword ptr [rcx + FSOUND_CHANNEL_mixposlo]
    sub  eax, edi
    shr  edx, 1
    imul edx
    shl  edi, volumeramps_pow-1
    shld edx, eax, volumeramps_pow
    add  edx, edi
IF RAMP_NONE
    mov  eax, edx
    imul edx, dword ptr [rcx + FSOUND_CHANNEL_ramp_rightvolume]
    add  dword ptr [rsi], edx
    imul dword ptr [rcx + FSOUND_CHANNEL_ramp_leftvolume]
    add  dword ptr [rsi+4], eax
ELSE
    xchg eax, edx
    mov  edi, eax
    imul dword ptr [rcx + FSOUND_CHANNEL_ramp_rightvolume]
    shrd eax, edx, volumeramps_pow-1
    rol  edx, 1
    and  edx, 1
    add  eax, edx
    sar  eax, 1
    add  dword ptr [rsi], eax
    xchg eax, edi
    imul dword ptr [rcx + FSOUND_CHANNEL_ramp_leftvolume]
    shrd eax, edx, volumeramps_pow-1
    rol  edx, 1
    and  edx, 1
    add  eax, edx
    mov  edi, dword ptr [mix_ramp_right]
    sar  eax, 1
    add  dword ptr [rsi+4], eax
    mov  edx, dword ptr [mix_ramp_left]
    add  dword ptr [rcx + FSOUND_CHANNEL_ramp_rightvolume], edi
    add  dword ptr [rcx + FSOUND_CHANNEL_ramp_leftvolume], edx
ENDIF
    pop  rdx
    xor  eax, eax
    add  dword ptr [rcx + FSOUND_CHANNEL_mixposlo], ebp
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
    mov  edi, eax                    ; output units remaining
    mov  r14, rsi                    ; update current mix buffer
    mov  rsi, r15                    ; sample pointer
    lea  rax, [rsi + uF_SAMP_buff]
    sub  rbx, rax
    shr  rbx, 1
    mov  dword ptr [rcx + FSOUND_CHANNEL_mixpos], ebx

IF RAMP_NONE
    xor  edx, edx
ELSE
    ; did a volume ramp just finish?
    movzx edx, word ptr [rcx + FSOUND_CHANNEL_ramp_count]
    test edx, edx
    jz   DoOutputbuffEnd
    mov  eax, dword ptr [mix_count]
    cdq
    sub  word ptr [rcx + FSOUND_CHANNEL_ramp_count], ax
    jnz  DoOutputbuffEnd
    sub  eax, dword ptr [mix_count_before]
    mov  dword ptr [rcx + FSOUND_CHANNEL_ramp_leftspeed], edx
    neg  eax
    mov  dword ptr [rcx + FSOUND_CHANNEL_ramp_rightspeed], edx
    sbb  edx, edx
    test edi, edx
    jnz  CalculateLoopCount
    xor  edx, edx
ENDIF

DoOutputbuffEnd:
    cmp  byte ptr [mix_endflag], dl
    jne  MixExit
    movzx eax, byte ptr [rsi + uF_SAMP_loopmode]
    dec  eax                         ; FSOUND_LOOP_NORMAL = 1
    jnz  CheckBidiLoop
    mov  eax, dword ptr [rsi + uF_SAMP_loopstart]
    mov  ebp, dword ptr [rsi + uF_SAMP_looplen]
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
    dec  eax                         ; FSOUND_LOOP_BIDI = 2
    neg  eax
    adc  edx, -1
    movsxd rdx, edx                  ; 0 or -1 as a 64-bit mask
    and  dword ptr [rcx + FSOUND_CHANNEL_mixposlo], edx
    and  dword ptr [rcx + FSOUND_CHANNEL_mixpos], edx
    and  qword ptr [rcx + FSOUND_CHANNEL_fsptr], rdx
    jz   MixExit
    cmp  byte ptr [rcx + FSOUND_CHANNEL_speeddir], al
    je   BidiForward
BidiBackwards:
    mov  eax, dword ptr [rsi + uF_SAMP_loopstart]
    neg  ebp
    dec  eax
    sub  ebp, 1
    dec  byte ptr [rcx + FSOUND_CHANNEL_speeddir]
    sbb  eax, ebx
    mov  ebx, dword ptr [rsi + uF_SAMP_loopstart]
    add  ebx, eax
    cmp  eax, dword ptr [rsi + uF_SAMP_looplen]
    jl   BidiFinish
BidiForward:
    mov  eax, dword ptr [rsi + uF_SAMP_loopstart]
    add  eax, dword ptr [rsi + uF_SAMP_looplen]
    lea  edx, [eax-1]
    sbb  eax, ebx
    neg  ebp
    xchg eax, ebx
    sub  ebp, 1
    adc  ebx, edx
    inc  byte ptr [rcx + FSOUND_CHANNEL_speeddir]
    cmp  ebx, dword ptr [rsi + uF_SAMP_loopstart]
    jl   BidiBackwards
BidiFinish:
    mov  dword ptr [rcx + FSOUND_CHANNEL_mixposlo], ebp
ChkLoop_OK:
    test edi, edi
    mov  dword ptr [rcx + FSOUND_CHANNEL_mixpos], ebx
    jnz  CalculateLoopCount

MixExit:
    mov  edi, r10d                   ; restore remaining output length
MixExit_1:
    mov  rsi, r12
    add  rcx, FSOUND_CHANNEL_size
    cmp  rcx, qword ptr [r12 + uF_MOD_uFMOD_Ch - 36]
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
IF AMIGAPERIODS_ON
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
    movsx eax, byte ptr [rcx + uF_SAMP_finetune]
    mov  edi, edx
    jz   _do_inc
    cdq
    shl  edx, 1
_do_inc:
    inc  edx
exp2:
    fild dword ptr [rsp]
    fmul dword ptr [f0_0833]
    fld  st(0)
    frndint
    fsub st(1), st(0)
    fxch st(1)
    f2xm1
    fld1
    faddp st(1), st(0)
    fscale
    fstp st(1)
    fmul dword ptr [f13_375]
    fistp dword ptr [rsp]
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
ENDIF

; ----------------------------------------------------- VIBRATO/TREMOLO
IF VIBRATO_OR_VOLSLIDE
    IF TREMOLO_ON
VibratoOrTremolo:
; cptr+2 = RSI
    movzx ecx, byte ptr [rsi + uF_CHAN_vibpos-2]
    mov  al, byte ptr [rsi + uF_CHAN_wavecontrol-2]
    mov  edx, ecx
    add  dl, byte ptr [rsi + uF_CHAN_vibspeed-2]
    and  edx, 3Fh
    and  eax, 3
    mov  byte ptr [rsi + uF_CHAN_vibpos-2], dl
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
    movzx edx, byte ptr [r10+rcx]
    sbb  eax, eax
    xor  edx, eax
    sub  edx, eax
vibrato_default:
    movsx eax, byte ptr [rsi + uF_CHAN_vibdepth-2]
    imul edx
    sar  eax, 5
    ret
    ENDIF

Vibrato:
; cptr+2 = RSI
    IF TREMOLO_ON
    call VibratoOrTremolo
    sar  eax, 1
    ELSE
    movzx ecx, byte ptr [rsi + uF_CHAN_vibpos-2]
    mov  al, byte ptr [rsi + uF_CHAN_wavecontrol-2]
    mov  edx, ecx
    add  dl, byte ptr [rsi + uF_CHAN_vibspeed-2]
    and  edx, 3Fh
    and  eax, 3
    mov  byte ptr [rsi + uF_CHAN_vibpos-2], dl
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
    movzx edx, byte ptr [r10+rcx]
    sbb  eax, eax
    xor  edx, eax
    sub  edx, eax
vibrato_default_2:
    movsx eax, byte ptr [rsi + uF_CHAN_vibdepth-2]
    imul edx
    sar  eax, 6
    ENDIF
    mov  dword ptr [rsi + uF_CHAN_freqdelta-2], eax
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_FREQ
    ret
ENDIF

IF TREMOLO_ON
Tremolo:
; cptr+2 = RSI
    IF VIBRATO_OR_VOLSLIDE
    push rsi
    add  rsi, uF_CHAN_tremolopos-uF_CHAN_vibpos
    call VibratoOrTremolo
    pop  rsi
    ELSE
    movzx ecx, byte ptr [rsi + uF_CHAN_tremolopos-2]
    mov  al, byte ptr [rsi + uF_CHAN_wavecontrol-2]
    mov  edx, ecx
    add  dl, byte ptr [rsi + uF_CHAN_tremolospeed-2]
    and  edx, 3Fh
    and  eax, 3
    mov  byte ptr [rsi + uF_CHAN_tremolopos-2], dl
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
    movzx edx, byte ptr [r10+rcx]
    sbb  eax, eax
    xor  edx, eax
    sub  edx, eax
tremolo_default:
    movsx eax, byte ptr [rsi + uF_CHAN_tremolodepth-2]
    imul edx
    sar  eax, 5
    ENDIF
    mov  dword ptr [rsi + uF_CHAN_voldelta-2], eax
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    ret
ENDIF

IF PORTATO_OR_VOLSLIDE
Portamento:
; cptr+2 = RSI
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_FREQ
    mov  eax, dword ptr [rsi + uF_CHAN_freq-2]
    mov  ecx, dword ptr [rsi + uF_CHAN_portatarget-2]
    movzx edx, byte ptr [rsi + uF_CHAN_portaspeed-2]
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
    mov  dword ptr [rsi + uF_CHAN_freq-2], ecx
    ret
ENDIF

; ------------------------------------------------------------- ENVELOPE
IF VOLUME_OR_PANENVELOPE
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
sustain_loop  EQU -52   ; dword: sustain, loopstart, loopend
sustain_l1    EQU -51   ; byte 1 of sustain_loop
sustain_l2    EQU -50   ; byte 2 of sustain_loop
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
    IF PANENVELOPE_ON
    mov  edx, dword ptr [rdi + uF_INST_PANsustain - uF_INST_PANPoints]
    mov  dword ptr [rbp+sustain_loop], edx
    mov  cl, byte ptr [rdi + uF_INST_PANtype - uF_INST_PANPoints]
    movzx edx, byte ptr [rdi + uF_INST_PANnumpoints - uF_INST_PANPoints]
    ENDIF
    or   byte ptr [rsi + uF_CHAN_notectrl-2], al
    IF PANENVELOPE_ON
        IF VOLUMEENVELOPE_ON
        cmp  al, FMUSIC_VOLUME
        ENDIF
    lea  rax, [rsi + uF_CHAN_envpanstopped-2]
    ENDIF
    IF VOLUMEENVELOPE_ON
        IF PANENVELOPE_ON
        jnz  pan_or_vol_ok
        ENDIF
        add  rbx, uF_CHAN_envvol-uF_CHAN_envpan  ; sign-extended -12
        mov  eax, dword ptr [rdi + uF_INST_VOLsustain - uF_INST_PANPoints]
        mov  dword ptr [rbp+sustain_loop], eax
        mov  cl, byte ptr [rdi + uF_INST_VOLtype - uF_INST_PANPoints]
        movzx edx, byte ptr [rdi + uF_INST_VOLnumpoints - uF_INST_PANPoints]
        lea  rax, [rsi + uF_CHAN_envvolstopped-2]
        add  rdi, uF_INST_VOLPoints - uF_INST_PANPoints
pan_or_vol_ok:
    ENDIF
    cmp  byte ptr [rax], dh
    jne  goto_envelope_ret

    mov  dword ptr [rbp+env_type], ecx
    mov  qword ptr [rbp+envstopped], rax
    lea  rcx, [rsi + rbx + uF_CHAN_envpanpos-2]
    lea  rax, [rsi + rbx + uF_CHAN_envpandelta-2]
    mov  qword ptr [rbp+envdelta], rax
    lea  rax, [rsi + rbx + uF_CHAN_envpan-2]
    mov  qword ptr [rbp+env_value], rax
    lea  rax, [rsi + rbx + uF_CHAN_envpanfrac-2]
    lea  rbx, [rsi + rbx + uF_CHAN_envpantick-2]
    mov  qword ptr [rbp+valfrac], rax
    mov  qword ptr [rbp+env_tick], rbx

    mov  eax, dword ptr [rcx]
    cmp  eax, edx                    ; if(*pos >= numpoints) out of bound
    jge  envelope_done
    movzx eax, word ptr [rdi + rax*4]
    cmp  [rbx], eax
    jnz  add_envdelta
    test byte ptr [rbp+env_type], FMUSIC_ENVELOPE_LOOP
    jz   loop_ok
    movzx eax, byte ptr [rbp+sustain_l2]
    cmp  [rcx], eax
    jnz  loop_ok
    movzx eax, byte ptr [rbp+sustain_l1]
    mov  [rcx], eax
    movzx eax, word ptr [rdi + rax*4]
    mov  [rbx], eax
loop_ok:
    mov  eax, dword ptr [rcx]
    mov  dword ptr [rbp+env_pos], eax
    lea  rax, [rdi + rax*4]
    dec  edx
    movzx ebx, word ptr [rax]
    cmp  [rcx], edx
    mov  edi, dword ptr [rax+4]      ; packed tick/volume of next point
    movzx eax, word ptr [rax+2]
    mov  dword ptr [rbp+env_next], edi
    mov  rdx, qword ptr [rbp+env_value]
    mov  [rdx], eax
    jne  env_continue
    mov  rax, qword ptr [rbp+envstopped]
    inc  byte ptr [rax]
goto_envelope_ret:
    jmp  Envelope_Ret
env_continue:
    shl  eax, 16
    sub  edi, eax
    xchg eax, edi
    xor  ax, ax
    ; sustain
    test byte ptr [rbp+env_type], FMUSIC_ENVELOPE_SUSTAIN
    jz   not_sustain
    movzx edx, byte ptr [rbp+sustain_loop]
    cmp  dword ptr [rbp+env_pos], edx
    jne  not_sustain
    cmp  byte ptr [rsi + uF_CHAN_keyoff-2], al
    je   Envelope_Ret
not_sustain:
    ; interpolate 2 points to find delta step
    inc  dword ptr [rcx]
    mov  rcx, qword ptr [rbp+valfrac]
    mov  [rcx], edi
    mov  rdi, qword ptr [rbp+envdelta]
    movzx ecx, word ptr [rbp+env_next]
    and  dword ptr [rdi], 0
    sub  ecx, ebx
    jz   envelope_done
    cdq
    idiv ecx
    mov  [rdi], eax
    jmp  envelope_done
add_envdelta:
    mov  rax, qword ptr [rbp+envdelta]
    mov  ecx, dword ptr [rax]
    mov  rax, qword ptr [rbp+valfrac]
    add  [rax], ecx
envelope_done:
    mov  rdx, qword ptr [rbp+env_tick]
    mov  rax, qword ptr [rbp+valfrac]
    mov  rcx, qword ptr [rbp+env_value]
    mov  eax, dword ptr [rax]
    inc  dword ptr [rdx]
    sar  eax, 16
    mov  [rcx], eax
Envelope_Ret:
    leave
    pop  rbx
    pop  rdi
    ret
ENDIF

; ------------------------------------------------------------- VOLUME BYTE
IF VOLUMEBYTE_ON
VolByte:
; volume = EDX
; cptr+2 = RSI
    sub  edx, 16
    jb   switch_volume
    cmp  edx, 40h
    ja   switch_volume
    mov  dword ptr [rsi + uF_CHAN_volume-2], edx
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
    mov  byte ptr [rsi + uF_CHAN_portaspeed-2], dl
vol_z:
    and  byte ptr [rsi + uF_CHAN_notectrl-2], NOT_FMUSIC_TRIGGER
    IF PORTATO_OR_VOLSLIDE
    mov  eax, dword ptr [rsi + uF_CHAN_period-2]
    mov  dword ptr [rsi + uF_CHAN_portatarget-2], eax
    ENDIF
vol_default:
    ret
case_6:
    neg  edx
case_7:
    add  dword ptr [rsi + uF_CHAN_volume-2], edx
    ret
case_AB:
    mov  byte ptr [rsi + rax + uF_CHAN_vibspeed-1], dl
    ret
case_C:
    shl  edx, 4
    mov  dword ptr [rsi + uF_CHAN_pan-2], edx
    xchg eax, edx
case_D:
    neg  edx
case_E:
    add  dword ptr [rsi + uF_CHAN_pan-2], edx
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
    ret
ENDIF

IF TREMOR_ON
Tremor:
; cptr+2 = RSI
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    mov  dx, word ptr [rsi + uF_CHAN_tremorpos-2]
    cmp  dl, dh
    jbe  inc_pos
    mov  ecx, dword ptr [rsi + uF_CHAN_volume-2]
    neg  ecx
    mov  dword ptr [rsi + uF_CHAN_voldelta-2], ecx
inc_pos:
    add  dh, byte ptr [rsi + uF_CHAN_tremoroff-2]
    cmp  dl, dh
    jbe  Tremor_Ret
    mov  dl, -1
Tremor_Ret:
    inc  edx
    mov  byte ptr [rsi + uF_CHAN_tremorpos-2], dl
    ret
ENDIF

SetBPM:
; bpm = ECX
    test ecx, ecx
    mov  eax, FSOUND_MixRate*5/2
    jz   SetBPM_Ret
    cdq
    div  ecx
SetBPM_Ret:
    mov  dword ptr [_mod + uF_MOD_mixer_samplespertick], eax
    ret
