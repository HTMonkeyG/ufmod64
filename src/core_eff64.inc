; CORE_EFF64.INC
; --------------
; uFMOD x64 port: per-tick effects (DoEffs), S3/S4 handlers and DoFlags.

DoEffs:
; RSI = &_mod+36
; ECX = pattern array base
var_mod        EQU -8    ; QWORD
doeff_current  EQU -16   ; QWORD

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
    mov  qword ptr [rbp+var_mod], rsi

    mov  eax, dword ptr [rsi + uF_MOD_order-36]
    movzx ebx, byte ptr [rsi + rax + uF_MOD_orderlist-36]
    mov  eax, dword ptr [rsi + uF_MOD_row-36]
    mul  dword ptr [rsi + uF_MOD_numchannels-36]
    imul ebx, uF_PAT_size
    mov  rdx, qword ptr [rcx + rbx + uF_PAT_data]
    lea  rax, [rax+rax*4]
    test rdx, rdx
    jz   doeff_R
    add  rax, rdx
    mov  qword ptr [rbp+doeff_current], rax

    mov  eax, dword ptr [rsi + uF_MOD_numchannels-36]
    imul eax, uF_CHAN_size
    test eax, eax
    jz   doeff_R
    mov  r13, qword ptr [rsi + uF_MOD_uFMOD_Ch-36]
    add  r13, 2
    lea  r14, [r13 + rax]
    mov  rsi, r13

doeff_for_channels:
    movzx edi, byte ptr [rsi + uF_CHAN_inst-2]
    mov  rdx, qword ptr [rbp+var_mod]
    imul edi, uF_INST_size
    movzx eax, byte ptr [rsi + uF_CHAN_note-2]
    add  rdi, qword ptr [rdx + uF_MOD_instrument-36]
    mov  al, byte ptr [rdi + rax + uF_INST_keymap]
    cmp  al, 16
    jae  doeff_set_sptr
    mov  rdx, qword ptr [rdi + rax*8 + uF_INST_sample]
doeff_set_sptr:
    test rdx, rdx
    jnz  doeff_valid_sptr
    lea  rdx, DummySamp
doeff_valid_sptr:
    xor  ebx, ebx
IF INSTRUMENTVIBRATO_ON
    push rdi                         ; iptr
ENDIF
    push rdx                         ; sptr
    mov  dword ptr [rsi + uF_CHAN_voldelta-2], ebx
    mov  dword ptr [rsi + uF_CHAN_freqdelta-2], ebx
    mov  byte ptr [rsi + uF_CHAN_notectrl-2], bl
    ; PROCESS ENVELOPES
IF VOLUMEENVELOPE_ON
    test byte ptr [rdi + uF_INST_VOLtype], 1
    je   doeff_no_voltype
    mov  al, FMUSIC_VOLUME
    mov  rcx, rdi
    call Envelope
doeff_no_voltype:
ENDIF
IF PANENVELOPE_ON
    test byte ptr [rdi + uF_INST_PANtype], 1
    je   doeff_no_pantype
    mov  al, FMUSIC_PAN
    mov  rcx, rdi
    call Envelope
doeff_no_pantype:
ENDIF
    ; PROCESS VOLUME FADEOUT
    cmp  byte ptr [rsi + uF_CHAN_keyoff-2], bl
    je   doeff_fadevol_ok
    movzx eax, word ptr [rdi + uF_INST_VOLfade]
    sub  dword ptr [rsi + uF_CHAN_fadeoutvol-2], eax
    jns  doeff_fadevol_ns
    mov  dword ptr [rsi + uF_CHAN_fadeoutvol-2], ebx
doeff_fadevol_ns:
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
doeff_fadevol_ok:
IF VOLUMEBYTE_ON
    mov  rax, qword ptr [rbp+doeff_current]
    movzx eax, byte ptr [rax + uF_NOTE_uvolume]
    mov  ecx, eax
    shr  eax, 4
    and  cl, 0Fh
    sub  al, 6
    jz   doeff_case_vol6
    dec  eax
    jz   doeff_case_vol7
IF VIBRATO_ON
    sub  al, 4
    jz   doeff_case_volB
    dec  eax
    dec  eax
ELSE
    sub  al, 6
ENDIF
    jz   doeff_case_volD
    dec  eax
IF PORTATO_ON
    jz   doeff_case_volE
    dec  eax
    jnz  doeff_volbyte_end
    call Portamento
    jmp  doeff_volbyte_end
ELSE
    jnz  doeff_volbyte_end
ENDIF
doeff_case_volE:
    neg  ecx
doeff_case_volD:
    sub  dword ptr [rsi + uF_CHAN_pan-2], ecx
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
    jmp  doeff_volbyte_end
IF VIBRATO_ON
doeff_case_volB:
    mov  byte ptr [rsi + uF_CHAN_vibdepth-2], cl
    call Vibrato
    jmp  doeff_volbyte_end
ENDIF
doeff_case_vol6:
    neg  ecx
doeff_case_vol7:
    add  dword ptr [rsi + uF_CHAN_volume-2], ecx
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
doeff_volbyte_end:
ENDIF
    mov  rdx, qword ptr [rbp+doeff_current]
    movzx ebx, byte ptr [rdx + uF_NOTE_eparam]
    mov  ecx, ebx
    and  ebx, 0Fh
    movzx eax, byte ptr [rdx + uF_NOTE_effect]
    shr  cl, 4
IF ARPEGGIO_ON
ELSE
    dec  eax
ENDIF
IF TREMOR_ON
    cmp  al, 29
ELSE
    IF MULTIRETRIG_ON
        cmp  al, 27
    ELSE
        IF PANSLIDE_ON
            cmp  al, 25
        ELSE
            IF GLOBALVOLSLIDE_ON
                cmp  al, 17
            ELSE
                IF RETRIG_ON
                    cmp  al, 14
                ELSE
                    IF NOTECUT_ON
                        cmp  al, 14
                    ELSE
                        IF NOTEDELAY_ON
                            cmp  al, 14
                        ELSE
                            cmp  al, 10
                        ENDIF
                    ENDIF
                ENDIF
            ENDIF
        ENDIF
    ENDIF
ENDIF
IF ARPEGGIO_ON
    ja   doeff_s3_brk
ELSE
    jae  doeff_s3_brk
ENDIF
    lea  r10, S3_TBL
    call qword ptr [r10 + rax*8]
doeff_s3_brk:
    call DoFlags
    add  rsi, uF_CHAN_size
    add  qword ptr [rbp+doeff_current], uF_NOTE_size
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
IF ARPEGGIO_ON
    dq S3_C0
ENDIF
IF PORTAUP_ON
    dq S3_C1
ELSE
    dq S3_r
ENDIF
IF PORTADOWN_ON
    dq S3_C2
ELSE
    dq S3_r
ENDIF
IF PORTATO_ON
    dq Portamento
ELSE
    dq S3_r
ENDIF
IF VIBRATO_ON
    dq Vibrato
ELSE
    dq S3_r
ENDIF
IF PORTATOVOLSLIDE_ON
    dq S3_C5
ELSE
    dq S3_r
ENDIF
IF VIBRATOVOLSLIDE_ON
    dq S3_C6
ELSE
    dq S3_r
ENDIF
IF TREMOLO_ON
    dq Tremolo
ELSE
    dq S3_r
ENDIF
    dq S3_r
    dq S3_r
IF VOLUMESLIDE_ON
    dq S3_C10
ELSE
    dq S3_r
ENDIF
IF TREMOR_ON
    dq S3_r
    dq S3_r
    dq S3_r
    dq S3_C14
    dq S3_r
    dq S3_r
    IF GLOBALVOLSLIDE_ON
        dq S3_C17
    ELSE
        dq S3_r
    ENDIF
    dq S3_r
    dq S3_r
    dq S3_r
    dq S3_r
    dq S3_r
    dq S3_r
    dq S3_r
    IF PANSLIDE_ON
        dq S3_C25
    ELSE
        dq S3_r
    ENDIF
    dq S3_r
    IF MULTIRETRIG_ON
        dq S3_C27
    ELSE
        dq S3_r
    ENDIF
    dq S3_r
    dq Tremor
ELSE
    IF MULTIRETRIG_ON
        dq S3_r
        dq S3_r
        dq S3_r
        dq S3_C14
        dq S3_r
        dq S3_r
        IF GLOBALVOLSLIDE_ON
            dq S3_C17
        ELSE
            dq S3_r
        ENDIF
        dq S3_r
        dq S3_r
        dq S3_r
        dq S3_r
        dq S3_r
        dq S3_r
        dq S3_r
        IF PANSLIDE_ON
            dq S3_C25
        ELSE
            dq S3_r
        ENDIF
        dq S3_r
        dq S3_C27
    ELSE
        IF PANSLIDE_ON
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_C14
            dq S3_r
            dq S3_r
            IF GLOBALVOLSLIDE_ON
                dq S3_C17
            ELSE
                dq S3_r
            ENDIF
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_r
            dq S3_C25
        ELSE
            IF GLOBALVOLSLIDE_ON
                dq S3_r
                dq S3_r
                dq S3_r
                dq S3_C14
                dq S3_r
                dq S3_r
                dq S3_C17
            ELSE
                IF RETRIG_ON
                    dq S3_r
                    dq S3_r
                    dq S3_r
                    dq S3_C14
                ELSE
                    IF NOTECUT_ON
                        dq S3_r
                        dq S3_r
                        dq S3_r
                        dq S3_C14
                    ELSE
                        IF NOTEDELAY_ON
                            dq S3_r
                            dq S3_r
                            dq S3_r
                            dq S3_C14
                        ENDIF
                    ENDIF
                ENDIF
            ENDIF
        ENDIF
    ENDIF
ENDIF

IF VIBRATOVOLSLIDE_ON
S3_C6:
    call Vibrato
IF VOLUMESLIDE_ON
    IF PORTATOVOLSLIDE_ON
        jmp  S3_C10
    ENDIF
ELSE
    mov  cl, byte ptr [rsi + uF_CHAN_volslide-2]
    mov  eax, ecx
    and  eax, 0Fh
    shr  ecx, 4
    jz   doeff_volslide_ok
    xchg eax, ecx
    neg  eax
doeff_volslide_ok:
    sub  dword ptr [rsi + uF_CHAN_volume-2], eax
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    ret
ENDIF
ENDIF
IF PORTATOVOLSLIDE_ON
S3_C5:
    call Portamento
IF VOLUMESLIDE_ON
    xor  ecx, ecx
ELSE
    movzx ecx, byte ptr [rsi + uF_CHAN_volslide-2]
    mov  eax, ecx
    and  eax, 0Fh
    shr  ecx, 4
    jz   doeff_volslide_ok2
    xchg eax, ecx
    neg  eax
doeff_volslide_ok2:
    sub  dword ptr [rsi + uF_CHAN_volume-2], eax
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    ret
ENDIF
ENDIF
IF VOLUMESLIDE_ON
S3_C10:
    mov  cl, byte ptr [rsi + uF_CHAN_volslide-2]
    mov  eax, ecx
    and  eax, 0Fh
    shr  ecx, 4
    jz   doeff_volslide_ok3
    xchg eax, ecx
    neg  eax
doeff_volslide_ok3:
    sub  dword ptr [rsi + uF_CHAN_volume-2], eax
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    ret
ENDIF
IF PORTADOWN_ON
S3_C2:
    mov  al, byte ptr [rsi + uF_CHAN_portaupdown-2]
DoFreqSlide:
    mov  ecx, dword ptr [rsi + uF_CHAN_freq-2]
    lea  ecx, [rcx+rax*4]
    cmp  ecx, 1
    jge  DoFreqSlide_ok
    mov  ecx, 1
DoFreqSlide_ok:
    mov  dword ptr [rsi + uF_CHAN_freq-2], ecx
    and  dword ptr [rsi + uF_CHAN_freqdelta-2], 0
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_FREQ
    ret
ENDIF
IF PORTAUP_ON
S3_C1:
    mov  al, byte ptr [rsi + uF_CHAN_portaupdown-2]
IF PORTADOWN_ON
    neg  eax
    jmp  DoFreqSlide
ELSE
    shl  eax, 2
    mov  ecx, dword ptr [rsi + uF_CHAN_freq-2]
    sub  ecx, eax
    cmp  ecx, 1
    jge  DoFreqSlide_ok
    mov  ecx, 1
DoFreqSlide_ok:
    mov  dword ptr [rsi + uF_CHAN_freq-2], ecx
    and  dword ptr [rsi + uF_CHAN_freqdelta-2], 0
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_FREQ
    ret
ENDIF
ENDIF
IF ARPEGGIO_ON
S3_C0:
    cmp  byte ptr [rdx + uF_NOTE_eparam], ch
    jbe  doeff_arpeggio_ok
    mov  rax, qword ptr [rbp+var_mod]
    mov  eax, dword ptr [rax + uF_MOD_tick-36]
    mov  edi, 3
    cdq
    idiv edi
    dec  edx
    jz   doeff_arpeg_c1
    dec  edx
    jne  doeffs_enable_freq
    mov  ecx, ebx
doeff_arpeg_c1:
    mov  rax, qword ptr [rbp+var_mod]
    test byte ptr [rax + uF_MOD_flags-36], 1
    je   doeffs_flagsn1
doeffs_arpeggio_freqd:
    shl  ecx, 6
    mov  dword ptr [rsi + uF_CHAN_freqdelta-2], ecx
IF AMIGAPERIODS_ON
    jmp  doeffs_enable_freq
ENDIF
doeffs_flagsn1:
IF AMIGAPERIODS_ON
    movzx eax, byte ptr [rsi + uF_CHAN_realnote-2]
    mov  edi, eax
    add  eax, ecx
    mov  rcx, qword ptr [rsp+8]      ; [sptr]
    call AmigaPeriod
    xchg eax, edi
    mov  rcx, qword ptr [rsp+8]      ; [sptr]
    call AmigaPeriod
    sub  edi, eax
    mov  dword ptr [rsi + uF_CHAN_freqdelta-2], edi
ENDIF
doeffs_enable_freq:
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_FREQ
doeff_arpeggio_ok:
    ret
ENDIF
IF MULTIRETRIG_ON
S3_C27:
    mov  cl, byte ptr [rsi + uF_CHAN_retrigy-2]
    test ecx, ecx
    jz   doeff_multiretrig_ok2
    mov  rax, qword ptr [rbp+var_mod]
    mov  eax, dword ptr [rax + uF_MOD_tick-36]
    cdq
    idiv ecx
    test edx, edx
    jnz  doeff_multiretrig_ok2
    mov  cl, byte ptr [rsi + uF_CHAN_retrigx-2]
    and  ecx, 0Fh
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_TRIGGER
    dec  ecx
    mov  eax, dword ptr [rsi + uF_CHAN_volume-2]
    js   doeff_multiretrig_ok2
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    lea  r11, S4_TBL
    call qword ptr [r11 + rcx*8]
    mov  dword ptr [rsi + uF_CHAN_volume-2], eax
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
ENDIF
IF PANSLIDE_ON
S3_C25:
    mov  cl, byte ptr [rsi + uF_CHAN_panslide-2]
    mov  eax, ecx
    and  eax, 0Fh
    mov  edx, dword ptr [rsi + uF_CHAN_pan-2]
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
IF SETPANPOSITION_ON
S1_C8:
ENDIF
    mov  dword ptr [rsi + uF_CHAN_pan-2], edx
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
    ret
ENDIF
IF GLOBALVOLSLIDE_ON
S3_C17:
    mov  rcx, qword ptr [rbp+var_mod]
    mov  edx, dword ptr [rcx + uF_MOD_globalvolume-36]
    mov  al, byte ptr [rcx + uF_MOD_globalvsl-36]
    test al, 0F0h
    jnz  doeff_gvsl_slide_up
    and  eax, 0Fh
    neg  eax
    jmp  set_global_vol
doeff_gvsl_slide_up:
    shr  eax, 4
set_global_vol:
    add  edx, eax
IF SETGLOBALVOLUME_ON
ELSE
    mov  dword ptr [rcx + uF_MOD_globalvolume-36], edx
    ret
ENDIF
ENDIF
IF SETGLOBALVOLUME_ON
S1_C16:
    mov  rcx, qword ptr [rbp+var_mod]
    mov  dword ptr [rcx + uF_MOD_globalvolume-36], edx
    ret
ENDIF
S3_C14:
IF RETRIG_ON
    cmp  cl, FMUSIC_XM_RETRIG
    je   doeff_do_retrig
ENDIF
IF NOTECUT_ON
    sub  cl, FMUSIC_XM_NOTECUT
    jz   doeff_do_notecut
ENDIF
IF NOTEDELAY_ON
    IF NOTECUT_ON
        dec  cl
    ELSE
        cmp  cl, FMUSIC_XM_NOTEDELAY
    ENDIF
    jne  doeff_special_r
    mov  rcx, qword ptr [rbp+var_mod]
    xor  eax, eax
    cmp  dword ptr [rcx + uF_MOD_tick-36], ebx
    jne  doeff_notectrl_z
    mov  rdx, qword ptr [rsp+8]      ; [sptr]
    mov  dword ptr [rsi + uF_CHAN_fadeoutvol-2], 65536
    movzx edx, byte ptr [rdx + uF_SAMP_defvol]
    lea  ecx, [rax+9]
    mov  dword ptr [rsi + uF_CHAN_volume-2], edx
    mov  edx, dword ptr [rsi + uF_CHAN_envvol-2]
    lea  rdi, [rsi + uF_CHAN_envvoltick-2]
    cmp  ecx, edx
    sbb  edx, edx
    and  edx, 64
    mov  dword ptr [rsi + uF_CHAN_envvol-2], edx
    rep  stosd
    mov  cl, byte ptr [rsi + uF_CHAN_wavecontrol-2]
    cmp  cl, 4Fh
    jge  z2_tremolopos_ok
    mov  byte ptr [rsi + uF_CHAN_tremolopos-2], al
z2_tremolopos_ok:
    test cl, 0Ch
    jnz  z2_vibpos_ok
    mov  byte ptr [rsi + uF_CHAN_vibpos-2], al
z2_vibpos_ok:
    mov  eax, dword ptr [rsi + uF_CHAN_period-2]
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOL_OR_FREQ_OR_TR
    mov  dword ptr [rsi + uF_CHAN_freq-2], eax
IF VOLUMEBYTE_ON
    mov  rax, qword ptr [rbp+doeff_current]
    movzx edx, byte ptr [rax + uF_NOTE_uvolume]
    jmp  VolByte
ELSE
    ret
ENDIF
doeff_notectrl_z:
    mov  byte ptr [rsi + uF_CHAN_notectrl-2], al
doeff_special_r:
ENDIF
    ret
IF NOTECUT_ON
doeff_do_notecut:
    mov  rcx, qword ptr [rbp+var_mod]
    cmp  dword ptr [rcx + uF_MOD_tick-36], ebx
    jne  doeff_notecut_ok
    and  dword ptr [rsi + uF_CHAN_volume-2], 0
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME
doeff_notecut_ok:
    ret
ENDIF
IF RETRIG_ON
doeff_do_retrig:
    test ebx, ebx
    jz   doeff_retrig_ok
    mov  rax, qword ptr [rbp+var_mod]
    mov  eax, dword ptr [rax + uF_MOD_tick-36]
    cdq
    idiv ebx
    test edx, edx
    jne  doeff_retrig_ok
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOL_OR_FREQ_OR_TR
doeff_retrig_ok:
    ret
ENDIF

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
IF INSTRUMENTVIBRATO_ON
    ; instrument vibrato gets added to previous freqdeltas
    mov  rsi, qword ptr [rsp+flags_iptr]
    xor  eax, eax
    movzx edx, byte ptr [rsi + uF_INST_VIBtype]
    lea  rdi, [rbx + uF_CHAN_ivibpos-2]
    dec  edx
    js   ivib_case_0
    mov  al, 128
    jz   ivib_case_1
    dec  edx
    jz   ivib_case_2
    mov  dl, -128
    sub  edx, dword ptr [rdi]
trim:
    movzx edx, dl
    sub  eax, edx
    sar  eax, 1
    jmp  ivib_end_switch
ivib_case_2:
    mov  edx, dword ptr [rdi]
    sub  edx, eax
    jmp  trim
ivib_case_1:
    cmp  dword ptr [rdi], eax
    sbb  edx, edx
    and  edx, eax
    lea  eax, [rdx-64]
    jmp  ivib_end_switch
ivib_case_0:
    mov  ecx, dword ptr [rdi]
    mov  edx, ecx
    and  ecx, 7Fh
    cmp  ecx, 65
    adc  eax, -1
    xor  ecx, eax
    and  eax, 129
    add  ecx, eax
    shr  edx, 8
    lea  r10, sin64
    movzx eax, byte ptr [r10+rcx]
    sbb  edx, edx
    xor  eax, edx
    sub  eax, edx
ivib_end_switch:
    movzx edx, byte ptr [rsi + uF_INST_iVIBdepth]
    imul edx, eax
    movzx eax, byte ptr [rsi + uF_INST_VIBsweep]
    test eax, eax
    jz   sweep_ok
    mov  r8d, eax                    ; VIBsweep
    mov  eax, dword ptr [rbx + uF_CHAN_ivibsweeppos-2]
    imul edx
    idiv r8d                         ; eax=quotient, edx=remainder
    mov  r9d, eax                    ; quotient
    mov  eax, r8d                    ; eax = VIBsweep
    mov  edx, r9d                    ; edx = quotient
sweep_ok:
    sar  edx, 6
    add  dword ptr [rbx + uF_CHAN_freqdelta-2], edx
    mov  edx, dword ptr [rbx + uF_CHAN_ivibsweeppos-2]
    inc  edx
    cmp  edx, eax
    jle  sweeppos_ok
    xchg eax, edx
sweeppos_ok:
    movzx eax, byte ptr [rsi + uF_INST_VIBrate]
    add  eax, dword ptr [rdi]
    mov  dword ptr [rbx + uF_CHAN_ivibsweeppos-2], edx
    neg  ah
    or   byte ptr [rbx + uF_CHAN_notectrl-2], FMUSIC_FREQ
    neg  ah
    sbb  ah, 0
    mov  dword ptr [rdi], eax
ENDIF
    mov  rsi, qword ptr [rbx + uF_CHAN_cptr-2]
    test byte ptr [rbx + uF_CHAN_notectrl-2], FMUSIC_TRIGGER
    jz   no_trig
    ; TRIGGER: allocate a channel
    cmp  qword ptr [rsi + FSOUND_CHANNEL_fsptr], 0
    jz   no_swap
    ; swap between the two channel slots of this pair
    mov  rcx, rsi
    sub  rcx, qword ptr [_mod + uF_MOD_Channels]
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
    mov  qword ptr [rbx + uF_CHAN_cptr-2], rdi
    rep  movsd
    ; ramp out the old channel
    mov  dword ptr [rsi + FSOUND_CHANNEL_actualvolume - FSOUND_CHANNEL_fsptr], ecx
    mov  dword ptr [rsi + FSOUND_CHANNEL_leftvolume - FSOUND_CHANNEL_fsptr], ecx
    mov  dword ptr [rsi + FSOUND_CHANNEL_rightvolume - FSOUND_CHANNEL_fsptr], ecx
    pop  rsi
no_swap:
    lea  rdi, [rsi + FSOUND_CHANNEL_fsptr]
    mov  rax, qword ptr [rsp+flags_sptr]
    stosq                            ; fsptr
    xor  eax, eax
    mov  edx, dword ptr [rsi + FSOUND_CHANNEL_fsampleoffset]
    stosd                            ; mixposlo
    stosd                            ; ramp_leftvolume
    stosd                            ; ramp_rightvolume
    stosd                            ; ramp_count, speeddir
    mov  dword ptr [rsi + FSOUND_CHANNEL_fsampleoffset], eax
    mov  dword ptr [rsi + FSOUND_CHANNEL_mixpos], edx
no_trig:
    xor  ecx, ecx
    dec  cl                          ; ecx = 255
    test byte ptr [rbx + uF_CHAN_notectrl-2], FMUSIC_VOLUME
    jz   no_volume
    mov  eax, dword ptr [rbx + uF_CHAN_volume-2]
    add  eax, dword ptr [rbx + uF_CHAN_voldelta-2]
    mov  edx, eax
    shl  eax, 8
    sub  eax, edx
IF GLOBALVOL_ON
    imul dword ptr [_mod + uF_MOD_globalvolume]
ELSE
    shl  eax, 6
    cdq
ENDIF
    not  edx
    and  eax, edx
    cmp  eax, 0FF000h
    jle  vol_upper_bound_ok
    mov  eax, 0FF000h
vol_upper_bound_ok:
    mul  dword ptr [rbx + uF_CHAN_envvol-2]
    mul  dword ptr [rbx + uF_CHAN_fadeoutvol-2]
    shr  edx, 3
    mov  eax, dword ptr [rsi + FSOUND_CHANNEL_actualpan]
    mov  dword ptr [rsi + FSOUND_CHANNEL_actualvolume], edx
    mov  edi, edx
    imul edx
    idiv ecx
    mov  dword ptr [rsi + FSOUND_CHANNEL_leftvolume], eax
    mov  eax, ecx
    sub  eax, dword ptr [rsi + FSOUND_CHANNEL_actualpan]
    imul edi
    idiv ecx
    mov  dword ptr [rsi + FSOUND_CHANNEL_rightvolume], eax
no_volume:
    test byte ptr [rbx + uF_CHAN_notectrl-2], FMUSIC_PAN
    jz   no_pan
    mov  edi, 128
    mov  eax, dword ptr [rbx + uF_CHAN_pan-2]
    sub  eax, edi
    cdq
    xor  eax, edx
    sub  eax, edx
    sub  edi, eax
    mov  eax, dword ptr [rbx + uF_CHAN_envpan-2]
    sar  edi, 5
    sub  eax, 32
    imul edi
    add  eax, dword ptr [rbx + uF_CHAN_pan-2]
    cdq
    not  edx
    and  eax, edx
    mov  edi, dword ptr [rsi]
    cmp  eax, ecx
    mov  edx, ecx
    xchg eax, edi
    jae  pan_ae255
    imul edi
    idiv ecx
    mov  edx, edi
pan_ae255:
    xchg eax, edx
    mov  dword ptr [rsi + FSOUND_CHANNEL_actualpan], eax
    mov  dword ptr [rsi + FSOUND_CHANNEL_leftvolume], edx
    not  al
    imul dword ptr [rsi]
    idiv ecx
    mov  dword ptr [rsi + FSOUND_CHANNEL_rightvolume], eax
no_pan:
    test byte ptr [rbx + uF_CHAN_notectrl-2], FMUSIC_FREQ
    jz   no_freq
    mov  ecx, dword ptr [rbx + uF_CHAN_freq-2]
    xor  edx, edx
    add  ecx, dword ptr [rbx + uF_CHAN_freqdelta-2]
    lea  eax, [rdx+40]
    jle  freq_bounds_ok
    test byte ptr [_mod + uF_MOD_flags], 1
    jnz  modflags_n1
    mov  eax, 0DA7790h
    div  ecx
    xor  edx, edx
    jmp  freq_bounds_ok
modflags_n1:
    mov  eax, 4608
    sub  eax, dword ptr [rbx + uF_CHAN_freq-2]
    add  eax, dword ptr [rbx + uF_CHAN_freqdelta-2]
    push rax
    fild dword ptr [rsp]
    fmul dword ptr [f0_0013]
    fld  st(0)
    frndint
    fsub st(1), st(0)
    fxch st(1)
    f2xm1
    fld1
    faddp st(1), st(0)
    fscale
    fstp st(1)
    fmul dword ptr [f8363_0]
    fistp dword ptr [rsp]
    pop  rax
freq_bounds_ok:
    mov  ebx, FSOUND_MixRate
    div  ebx
    mov  dword ptr [rsi + FSOUND_CHANNEL_speedhi], eax
    div  ebx
    mov  dword ptr [rsi + FSOUND_CHANNEL_speedlo], eax
no_freq:
    pop  rdi
    pop  rsi
IF INSTRUMENTVIBRATO_ON
    ret  16
ELSE
    ret  8
ENDIF
