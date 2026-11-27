; CORE_NOTE64.INC
; ---------------
; uFMOD x64 port: per-row note processing (DoNote) and S1/S2 handlers.

DoNote:
; RSI = &_mod+36
; ECX = pattern array base (uF_PAT*)
var_mod         EQU -8    ; QWORD
donote_sptr     EQU -16   ; QWORD
donote_iptr     EQU -24   ; QWORD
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
    mov  qword ptr [rbp+var_mod], rsi

    ; point the note pointer at the current pattern/row/channel
    mov  eax, dword ptr [rsi + uF_MOD_order - 36]
    movzx ebx, byte ptr [rsi + rax + uF_MOD_orderlist - 36]
    mov  eax, dword ptr [rsi + uF_MOD_row - 36]
    imul ebx, uF_PAT_size
    lea  rbx, [rcx + rbx]
    mov  r15, rbx                    ; SW_Fill expects EBX=pattern ptr on return
    mov  ecx, dword ptr [rsi + uF_MOD_numchannels - 36]
IF PATTERNBREAK_ON
    IF PATTERNJUMP_ON
    mov  byte ptr [rbp+donote_jumpflag], ch
    ENDIF
ENDIF
    mul  ecx
    lea  rdi, [rax+rax*4]            ; x SIZE FMUSIC_NOTE
    mov  rdx, qword ptr [rbx + uF_PAT_data]
    test rdx, rdx
    jz   donote_exit
    add  rdi, rdx                    ; note pointer
    imul ecx, uF_CHAN_size
    test ecx, ecx
    jz   donote_exit
    mov  r13, qword ptr [rsi + uF_MOD_uFMOD_Ch - 36]
    add  r13, 2
    lea  r14, [r13 + rcx]            ; channel loop end
    mov  rsi, r13

donote_for_channels:
    mov  bl, byte ptr [rdi + uF_NOTE_eparam]
    mov  al, byte ptr [rdi + uF_NOTE_effect]
    and  ebx, 0Fh
    cmp  al, FMUSIC_XM_PORTATO
    je   donote_doporta
    cmp  al, FMUSIC_XM_PORTATOVOLSLIDE
donote_doporta:
    setz byte ptr [rbp+donote_porta]
    ; store note and instrument number if present
    mov  cl, byte ptr [rdi + uF_NOTE_number]
    jz   donote_rem_note
    dec  cl
    js   donote_rem_inst
    mov  byte ptr [rsi + uF_CHAN_inst-2], cl
donote_rem_inst:
    mov  cl, byte ptr [rdi]
    dec  ecx
    cmp  cl, 96
    jae  donote_rem_note
    mov  byte ptr [rsi + uF_CHAN_note-2], cl
donote_rem_note:
    movzx ecx, byte ptr [rsi + uF_CHAN_inst-2]
    imul ecx, uF_INST_size
    mov  rax, qword ptr [rbp+var_mod]
    mov  r8, qword ptr [rax + uF_MOD_instrument - 36]
    add  r8, rcx                     ; r8 = instrument pointer
    movzx eax, byte ptr [rsi + uF_CHAN_note-2]
    mov  al, byte ptr [r8 + rax + uF_INST_keymap]
    cmp  al, 16
    mov  qword ptr [rbp+donote_iptr], r8
    jae  donote_set_sptr
    mov  rdx, qword ptr [r8 + rax*8 + uF_INST_sample]
donote_set_sptr:
    test rdx, rdx
    jnz  donote_valid_sptr
    lea  rdx, DummySamp
donote_valid_sptr:
    mov  qword ptr [rbp+donote_sptr], rdx
IF NOTEDELAY_ON
    mov  ecx, dword ptr [rsi + uF_CHAN_freq-2]
    mov  eax, dword ptr [rsi + uF_CHAN_volume-2]
    mov  dword ptr [rbp+donote_oldfreq], ecx
    mov  ecx, dword ptr [rsi + uF_CHAN_pan-2]
    mov  dword ptr [rbp+donote_currtick], eax
    mov  dword ptr [rbp+donote_oldpan], ecx
ENDIF
IF TREMOLO_ON
    mov  al, byte ptr [rdi + uF_NOTE_effect]
    cmp  al, FMUSIC_XM_TREMOLO
    je   donote_tremolo_vol
    cmp  byte ptr [rsi + uF_CHAN_recenteffect-2], FMUSIC_XM_TREMOLO
    jne  donote_tremolo_vol
    mov  ecx, dword ptr [rsi + uF_CHAN_voldelta-2]
    add  dword ptr [rsi + uF_CHAN_volume-2], ecx
donote_tremolo_vol:
    mov  byte ptr [rsi + uF_CHAN_recenteffect-2], al
ENDIF
    xor  ecx, ecx
    mov  dword ptr [rsi + uF_CHAN_voldelta-2], ecx
    mov  dword ptr [rsi + uF_CHAN_freqdelta-2], ecx
    mov  byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME_OR_FREQ

    ; PROCESS NOTE
    mov  cl, byte ptr [rdi]
    dec  ecx
    cmp  cl, 96
    jae  donote_note_ok
    movsx eax, byte ptr [rdx + uF_SAMP_relative]
    add  ecx, eax
    mov  rax, qword ptr [rbp+var_mod]
    mov  byte ptr [rsi + uF_CHAN_realnote-2], cl
    test byte ptr [rax + uF_MOD_flags - 36], 1
    je   donote_flagsn1
    mov  rax, qword ptr [rbp+donote_sptr]
    movsx eax, byte ptr [rax + uF_SAMP_finetune]
    cdq
    shl  ecx, 6
    sub  eax, edx
    sar  eax, 1
    lea  eax, [rcx+rax-7680]
    neg  eax
IF AMIGAPERIODS_ON
    jmp  donote_chk_porta
donote_flagsn1:
    xchg eax, ecx
    mov  rcx, qword ptr [rbp+donote_sptr]
    call AmigaPeriod
donote_chk_porta:
    mov  dword ptr [rsi + uF_CHAN_period-2], eax
ELSE
    mov  dword ptr [rsi + uF_CHAN_period-2], eax
donote_flagsn1:
    mov  eax, dword ptr [rsi + uF_CHAN_period-2]
ENDIF
    cmp  byte ptr [rbp+donote_porta], 0
    jne  donote_freq_ok
    mov  dword ptr [rsi + uF_CHAN_freq-2], eax
donote_freq_ok:
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_TRIGGER

donote_note_ok:
    ; PROCESS INSTRUMENT NUMBER
    cmp  byte ptr [rdi + uF_NOTE_number], 0
    je   donote_zcptr_ok
    mov  rax, qword ptr [rbp+donote_sptr]
    push rdi
    mov  ecx, 9
    movzx ecx, byte ptr [rax + uF_SAMP_defvol]
    mov  dword ptr [rsi + uF_CHAN_volume-2], ecx
    mov  ecx, 9
    movzx eax, byte ptr [rax + uF_SAMP_defpan]
    mov  dword ptr [rsi + uF_CHAN_pan-2], eax
    mov  dword ptr [rsi + uF_CHAN_envvol-2], 64
    mov  dword ptr [rsi + uF_CHAN_envpan-2], 32
    mov  dword ptr [rsi + uF_CHAN_fadeoutvol-2], 65536
    lea  rdi, [rsi + uF_CHAN_envvoltick-2]
    xor  eax, eax
    rep  stosd
    ; retrigger tremolo and vibrato waveforms
    mov  cl, byte ptr [rsi + uF_CHAN_wavecontrol-2]
    pop  rdi
    cmp  cl, 4Fh
    jge  z_tremolopos_ok
    mov  byte ptr [rsi + uF_CHAN_tremolopos-2], al
z_tremolopos_ok:
    test cl, 0Ch
    jnz  z_vibpos_ok
    mov  byte ptr [rsi + uF_CHAN_vibpos-2], al
z_vibpos_ok:
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_VOLUME_OR_PAN

donote_zcptr_ok:
IF VOLUMEBYTE_ON
    movzx edx, byte ptr [rdi + uF_NOTE_uvolume]
    call VolByte
ENDIF
    ; PROCESS KEY OFF
    cmp  byte ptr [rdi], 97
    jae  donote_set_keyoff
    cmp  byte ptr [rdi + uF_NOTE_effect], FMUSIC_XM_KEYOFF
    jne  donote_keyoff_ok
donote_set_keyoff:
    inc  byte ptr [rsi + uF_CHAN_keyoff-2]
donote_keyoff_ok:
    ; PROCESS ENVELOPES
IF VOLUMEENVELOPE_ON
    mov  rcx, qword ptr [rbp+donote_iptr]
    test byte ptr [rcx + uF_INST_VOLtype], 1
    jz   donote_no_voltype
    mov  al, FMUSIC_VOLUME
    call Envelope
    jmp  donote_volenv_ok
donote_no_voltype:
ENDIF
    cmp  byte ptr [rsi + uF_CHAN_keyoff-2], 0
    je   donote_volenv_ok
    and  dword ptr [rsi + uF_CHAN_envvol-2], 0
donote_volenv_ok:
IF PANENVELOPE_ON
    mov  rcx, qword ptr [rbp+donote_iptr]
    test byte ptr [rcx + uF_INST_PANtype], 1
    je   donote_no_pantype
    mov  al, FMUSIC_PAN
    call Envelope
donote_no_pantype:
ENDIF
    ; PROCESS VOLUME FADEOUT
    cmp  byte ptr [rsi + uF_CHAN_keyoff-2], 0
    mov  rcx, qword ptr [rbp+donote_iptr]
    je   donote_fadevol_ok
    movzx eax, word ptr [rcx + uF_INST_VOLfade]
    sub  dword ptr [rsi + uF_CHAN_fadeoutvol-2], eax
    jns  donote_fadevol_ok
    and  dword ptr [rsi + uF_CHAN_fadeoutvol-2], 0
donote_fadevol_ok:
    ; PROCESS TICK 0 EFFECTS
    movzx eax, byte ptr [rdi + uF_NOTE_effect]
    dec  eax
    movzx edx, byte ptr [rdi + uF_NOTE_eparam]
IF EXTRAFINEPORTA_ON
    cmp  al, 32
ELSE
    IF TREMOR_ON
    cmp  al, 28
    ELSE
        IF MULTIRETRIG_ON
        cmp  al, 26
        ELSE
            IF PANSLIDE_ON
            cmp  al, 24
            ELSE
                IF SETENVELOPEPOS_ON
                cmp  al, 20
                ELSE
                    IF GLOBALVOLSLIDE_ON
                    cmp  al, 16
                    ELSE
                        IF SETGLOBALVOLUME_ON
                        cmp  al, 15
                        ELSE
                            IF SETSPEED_ON
                            cmp  al, 14
                            ELSE
                            cmp  al, 13
                            ENDIF
                        ENDIF
                    ENDIF
                ENDIF
            ENDIF
        ENDIF
    ENDIF
ENDIF
    ja   donote_s1_brk
    lea  r10, S1_TBL
    test edx, edx
    call qword ptr [r10 + rax*8]
donote_s1_brk:
IF INSTRUMENTVIBRATO_ON
    push qword ptr [rbp+donote_iptr]
ENDIF
    push qword ptr [rbp+donote_sptr]
    call DoFlags
    add  rsi, uF_CHAN_size
    add  rdi, uF_NOTE_size
    cmp  rsi, r14
    jl   donote_for_channels

donote_exit:
    mov  rbx, r15                    ; return pattern pointer in EBX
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
IF PORTAUP_OR_DOWN_ON
    dq S1_C1, S1_C1
ELSE
    dq S1_r, S1_r
ENDIF
IF PORTATO_ON
    dq S1_C3
ELSE
    dq S1_r
ENDIF
IF VIBRATO_ON
    dq S1_C4
ELSE
    dq S1_r
ENDIF
IF PORTATOVOLSLIDE_ON
    dq S1_C5
ELSE
    dq S1_r
ENDIF
IF VIBRATOVOLSLIDE_ON
    dq S1_C6
ELSE
    dq S1_r
ENDIF
IF TREMOLO_ON
    dq S1_C7
ELSE
    dq S1_r
ENDIF
IF SETPANPOSITION_ON
    dq S1_C8
ELSE
    dq S1_r
ENDIF
IF SETSAMPLEOFFSET_ON
    dq S1_C9
ELSE
    dq S1_r
ENDIF
IF VOLUMESLIDE_ON
    dq S1_C10
ELSE
    dq S1_r
ENDIF
IF PATTERNJUMP_ON
    dq S1_C11
ELSE
    dq S1_r
ENDIF
IF SETVOLUME_ON
    dq S1_C12
ELSE
    dq S1_r
ENDIF
IF PATTERNBREAK_ON
    dq S1_C13
ELSE
    dq S1_r
ENDIF
    dq S1_C14
IF EXTRAFINEPORTA_ON
    IF SETSPEED_ON
        dq S1_C15
    ELSE
        dq S1_r
    ENDIF
    IF SETGLOBALVOLUME_ON
        dq S1_C16
    ELSE
        dq S1_r
    ENDIF
    IF GLOBALVOLSLIDE_ON
        dq S1_C17
    ELSE
        dq S1_r
    ENDIF
    dq S1_r
    dq S1_r
    dq S1_r
    IF SETENVELOPEPOS_ON
        dq S1_C21
    ELSE
        dq S1_r
    ENDIF
    dq S1_r
    dq S1_r
    dq S1_r
    IF PANSLIDE_ON
        dq S1_C25
    ELSE
        dq S1_r
    ENDIF
    dq S1_r
    IF MULTIRETRIG_ON
        dq S1_C27
    ELSE
        dq S1_r
    ENDIF
    dq S1_r
    IF TREMOR_ON
        dq S1_C29
    ELSE
        dq S1_r
    ENDIF
    dq S1_r
    dq S1_r
    dq S1_r
    dq S1_C33
ELSE
    IF TREMOR_ON
        IF SETSPEED_ON
            dq S1_C15
        ELSE
            dq S1_r
        ENDIF
        IF SETGLOBALVOLUME_ON
            dq S1_C16
        ELSE
            dq S1_r
        ENDIF
        IF GLOBALVOLSLIDE_ON
            dq S1_C17
        ELSE
            dq S1_r
        ENDIF
        dq S1_r
        dq S1_r
        dq S1_r
        IF SETENVELOPEPOS_ON
            dq S1_C21
        ELSE
            dq S1_r
        ENDIF
        dq S1_r
        dq S1_r
        dq S1_r
        IF PANSLIDE_ON
            dq S1_C25
        ELSE
            dq S1_r
        ENDIF
        dq S1_r
        IF MULTIRETRIG_ON
            dq S1_C27
        ELSE
            dq S1_r
        ENDIF
        dq S1_r
        dq S1_C29
    ELSE
        IF MULTIRETRIG_ON
            IF SETSPEED_ON
                dq S1_C15
            ELSE
                dq S1_r
            ENDIF
            IF SETGLOBALVOLUME_ON
                dq S1_C16
            ELSE
                dq S1_r
            ENDIF
            IF GLOBALVOLSLIDE_ON
                dq S1_C17
            ELSE
                dq S1_r
            ENDIF
            dq S1_r
            dq S1_r
            dq S1_r
            IF SETENVELOPEPOS_ON
                dq S1_C21
            ELSE
                dq S1_r
            ENDIF
            dq S1_r
            dq S1_r
            dq S1_r
            IF PANSLIDE_ON
                dq S1_C25
            ELSE
                dq S1_r
            ENDIF
            dq S1_r
            dq S1_C27
        ELSE
            IF PANSLIDE_ON
                IF SETSPEED_ON
                    dq S1_C15
                ELSE
                    dq S1_r
                ENDIF
                IF SETGLOBALVOLUME_ON
                    dq S1_C16
                ELSE
                    dq S1_r
                ENDIF
                IF GLOBALVOLSLIDE_ON
                    dq S1_C17
                ELSE
                    dq S1_r
                ENDIF
                dq S1_r
                dq S1_r
                dq S1_r
                IF SETENVELOPEPOS_ON
                    dq S1_C21
                ELSE
                    dq S1_r
                ENDIF
                dq S1_r
                dq S1_r
                dq S1_r
                dq S1_C25
            ELSE
                IF SETENVELOPEPOS_ON
                    IF SETSPEED_ON
                        dq S1_C15
                    ELSE
                        dq S1_r
                    ENDIF
                    IF SETGLOBALVOLUME_ON
                        dq S1_C16
                    ELSE
                        dq S1_r
                    ENDIF
                    IF GLOBALVOLSLIDE_ON
                        dq S1_C17
                    ELSE
                        dq S1_r
                    ENDIF
                    dq S1_r
                    dq S1_r
                    dq S1_r
                    dq S1_C21
                ELSE
                    IF GLOBALVOLSLIDE_ON
                        IF SETSPEED_ON
                            dq S1_C15
                        ELSE
                            dq S1_r
                        ENDIF
                        IF SETGLOBALVOLUME_ON
                            dq S1_C16
                        ELSE
                            dq S1_r
                        ENDIF
                        dq S1_C17
                    ELSE
                        IF SETGLOBALVOLUME_ON
                            IF SETSPEED_ON
                                dq S1_C15
                            ELSE
                                dq S1_r
                            ENDIF
                            dq S1_C16
                        ELSE
                            IF SETSPEED_ON
                                dq S1_C15
                            ENDIF
                        ENDIF
                    ENDIF
                ENDIF
            ENDIF
        ENDIF
    ENDIF
ENDIF

IF PORTAUP_OR_DOWN_ON
S1_C1:
    jz   donote_xm_porta_end
    mov  byte ptr [rsi + uF_CHAN_portaupdown-2], dl
donote_xm_porta_end:
    ret
ENDIF
IF PORTATO_ON
S1_C3:
    jz   donote_xm_portato_end
    mov  byte ptr [rsi + uF_CHAN_portaspeed-2], dl
donote_xm_portato_end:
IF PORTATOVOLSLIDE_ON
    jmp  donote_xm_portavolsl_end
ELSE
    mov  eax, dword ptr [rsi + uF_CHAN_period-2]
    and  byte ptr [rsi + uF_CHAN_notectrl-2], NOT_FMUSIC_TRIGGER_OR_FRQ
    mov  dword ptr [rsi + uF_CHAN_portatarget-2], eax
    ret
ENDIF
ENDIF
IF PORTATOVOLSLIDE_ON
S1_C5:
    jz   donote_xm_portavolsl_end
    mov  byte ptr [rsi + uF_CHAN_volslide-2], dl
donote_xm_portavolsl_end:
    mov  eax, dword ptr [rsi + uF_CHAN_period-2]
    and  byte ptr [rsi + uF_CHAN_notectrl-2], NOT_FMUSIC_TRIGGER_OR_FRQ
    mov  dword ptr [rsi + uF_CHAN_portatarget-2], eax
    ret
ENDIF
IF VIBRATO_ON
S1_C4:
    shr  edx, 4
    jz   donote_vib_x_ok
    mov  byte ptr [rsi + uF_CHAN_vibspeed-2], dl
donote_vib_x_ok:
    test ebx, ebx
    jz   donote_vib_y_ok
    mov  byte ptr [rsi + uF_CHAN_vibdepth-2], bl
donote_vib_y_ok:
IF VIBRATOVOLSLIDE_ON
    xor  eax, eax
ELSE
    jmp  Vibrato
ENDIF
ENDIF
IF VIBRATOVOLSLIDE_ON
S1_C6:
    jz   donote_xm_vibvolsl_end
    mov  byte ptr [rsi + uF_CHAN_volslide-2], dl
donote_xm_vibvolsl_end:
    jmp  Vibrato
ENDIF
IF TREMOLO_ON
S1_C7:
    shr  edx, 4
    jz   donote_trem_x_ok
    mov  byte ptr [rsi + uF_CHAN_tremolospeed-2], dl
donote_trem_x_ok:
    test ebx, ebx
    jz   donote_trem_y_ok
    mov  byte ptr [rsi + uF_CHAN_tremolodepth-2], bl
donote_trem_y_ok:
    ret
ENDIF
IF SETPANPOSITION_ON
    IF PANSLIDE_ON
    ELSE
S1_C8:
        mov  dword ptr [rsi + uF_CHAN_pan-2], edx
        or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
        ret
    ENDIF
ENDIF
IF SETSAMPLEOFFSET_ON
S1_C9:
    shl  edx, 8
    jz   donote_soffset_ok
    mov  dword ptr [rsi + uF_CHAN_sampleoffset-2], edx
donote_soffset_ok:
    mov  r8, qword ptr [rbp+donote_sptr]
    mov  edx, dword ptr [r8 + uF_SAMP_loopstart]
    add  edx, dword ptr [r8 + uF_SAMP_looplen]
    mov  eax, dword ptr [rsi + uF_CHAN_sampleoffset-2]
    cmp  eax, edx
    mov  rcx, qword ptr [rsi + uF_CHAN_cptr-2]
    jb   donote_set_offset
    xor  eax, eax
    and  byte ptr [rsi + uF_CHAN_notectrl-2], NOT_FMUSIC_TRIGGER
    mov  dword ptr [rcx + FSOUND_CHANNEL_mixpos], eax
    mov  dword ptr [rcx + FSOUND_CHANNEL_mixposlo], eax
donote_set_offset:
    mov  dword ptr [rcx + FSOUND_CHANNEL_fsampleoffset], eax
    ret
ENDIF
IF VOLUMESLIDE_ON
S1_C10:
    jz   donote_volslide_ok
    mov  byte ptr [rsi + uF_CHAN_volslide-2], dl
donote_volslide_ok:
    ret
ENDIF
IF PATTERNJUMP_ON
S1_C11:
    mov  rax, qword ptr [rbp+var_mod]
    and  dword ptr [rax + uF_MOD_nextrow-36], 0
    mov  dword ptr [rax + uF_MOD_nextorder-36], edx
IF PATTERNBREAK_ON
    inc  byte ptr [rbp+donote_jumpflag]
donote_set_nextord:
ENDIF
    movzx ecx, word ptr [rax + uF_MOD_numorders-36]
    cmp  dword ptr [rax + uF_MOD_nextorder-36], ecx
    jl   donote_nextorder_ok
    and  dword ptr [rax + uF_MOD_nextorder-36], 0
donote_nextorder_ok:
    ret
ENDIF
IF PATTERNBREAK_ON
S1_C13:
    shr  edx, 4
    lea  edx, [rdx+rdx*4]
    lea  ecx, [rbx+rdx*2]
    mov  rax, qword ptr [rbp+var_mod]
    mov  dword ptr [rax + uF_MOD_nextrow-36], ecx
IF PATTERNJUMP_ON
    cmp  byte ptr [rbp+donote_jumpflag], 0
    jne  donote_nextorder_ok
ENDIF
    mov  ecx, dword ptr [rax + uF_MOD_order-36]
    inc  ecx
    mov  dword ptr [rax + uF_MOD_nextorder-36], ecx
IF PATTERNJUMP_ON
    jmp  donote_set_nextord
ELSE
    movzx ecx, word ptr [rax + uF_MOD_numorders-36]
    cmp  dword ptr [rax + uF_MOD_nextorder-36], ecx
    jl   donote_jump_pat
    and  dword ptr [rax + uF_MOD_nextorder-36], 0
donote_jump_pat:
    ret
ENDIF
ENDIF
IF SETSPEED_ON
S1_C15:
    cmp  dl, 20h
    mov  ecx, edx
    jae  donote_setbpm
    mov  rax, qword ptr [rbp+var_mod]
    mov  dword ptr [rax + uF_MOD_speed-36], ecx
    ret
donote_setbpm:
    jmp  SetBPM
ENDIF
IF GLOBALVOLSLIDE_ON
S1_C17:
    jz   donote_globalvsl_ok
    mov  rcx, qword ptr [rbp+var_mod]
    mov  byte ptr [rcx + uF_MOD_globalvsl-36], dl
donote_globalvsl_ok:
    ret
ENDIF
IF SETENVELOPEPOS_ON
S1_C21:
    test byte ptr [rcx + uF_INST_VOLtype], 1
    je   donote_envelope_r
    lea  rbx, [rcx + uF_INST_VOLPoints+4]
    movzx ecx, byte ptr [rcx + uF_INST_VOLnumpoints]
    xor  eax, eax
    cmp  dx, word ptr [rbx]
    jbe  donote_env_endwhile
donote_envwhile:
    cmp  eax, ecx
    je   donote_env_endwhile
    inc  eax
    cmp  dx, word ptr [rbx + rax*4]
    ja   donote_envwhile
donote_env_endwhile:
    mov  dword ptr [rsi + uF_CHAN_envvolpos-2], eax
    dec  ecx
    cmp  eax, ecx
    setnl byte ptr [rsi + uF_CHAN_envvolstopped-2]
    jl   donote_env_continue
    movzx eax, word ptr [rbx + rcx*4 - 2]
    mov  dword ptr [rsi + uF_CHAN_envvol-2], eax
donote_envelope_r:
    ret
donote_env_continue:
    mov  dword ptr [rsi + uF_CHAN_envvoltick-2], edx
    mov  ecx, dword ptr [rbx + rax*4 - 4]
    mov  edx, ecx
    movzx ecx, cx
    mov  dword ptr [rbp+donote_currtick], ecx
    mov  ecx, dword ptr [rbx + rax*4]
    mov  eax, ecx
    movzx ecx, cx
    xor  dx, dx
    sub  ecx, dword ptr [rbp+donote_currtick]
    push rdx
    jz   donote_no_tickdiff
    xor  ax, ax
    sub  eax, edx
    cdq
    idiv ecx
    xchg eax, ecx
donote_no_tickdiff:
    mov  dword ptr [rsi + uF_CHAN_envvoldelta-2], ecx
    mov  eax, dword ptr [rsi + uF_CHAN_envvoltick-2]
    sub  eax, dword ptr [rbp+donote_currtick]
    imul ecx
    pop  rdx
    add  eax, edx
    mov  dword ptr [rsi + uF_CHAN_envvolfrac-2], eax
    shr  eax, 16
    mov  dword ptr [rsi + uF_CHAN_envvol-2], eax
    inc  dword ptr [rsi + uF_CHAN_envvolpos-2]
    ret
ENDIF
IF PANSLIDE_ON
S1_C25:
    jz   donote_panslide_ok
    mov  byte ptr [rsi + uF_CHAN_panslide-2], dl
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
donote_panslide_ok:
    ret
ENDIF
IF MULTIRETRIG_ON
S1_C27:
    jz   donote_multiretrig_ok
    shr  edx, 4
    mov  dh, bl
    mov  word ptr [rsi + uF_CHAN_retrigx-2], dx
donote_multiretrig_ok:
    ret
ENDIF
IF TREMOR_ON
S1_C29:
    jz   donote_do_tremor
    shr  edx, 4
    mov  dh, bl
    mov  word ptr [rsi + uF_CHAN_tremoron-2], dx
donote_do_tremor:
    jmp  Tremor
ENDIF
IF EXTRAFINEPORTA_ON
S1_C33:
    shr  edx, 4
    dec  edx
    jnz  donote_paramx_n1
    test ebx, ebx
    jz   donote_paramy_z1
    mov  byte ptr [rsi + uF_CHAN_xtraportaup-2], bl
donote_paramy_z1:
    movzx eax, byte ptr [rsi + uF_CHAN_xtraportaup-2]
    sub  dword ptr [rsi + uF_CHAN_freq-2], eax
donote_paramx_n1:
    dec  edx
    jnz  donote_paramx_n2
    test ebx, ebx
    jz   donote_paramy_z2
    mov  byte ptr [rsi + uF_CHAN_xtraportadown-2], bl
donote_paramy_z2:
    movzx eax, byte ptr [rsi + uF_CHAN_xtraportadown-2]
    add  dword ptr [rsi + uF_CHAN_freq-2], eax
donote_paramx_n2:
ENDIF
S2_r:
    ret

S1_C14:
    shr  edx, 4
    dec  edx
IF FINEPORTAUP_ON
ELSE
    dec  edx
ENDIF
IF PATTERNDELAY_ON
    cmp  dl, 13
ELSE
    IF NOTEDELAY_ON
        cmp  dl, 12
    ELSE
        IF FINEVOLUMESLIDE_ON
            cmp  dl, 10
        ELSE
            IF SETPANPOSITION16_ON
                cmp  dl, 7
            ELSE
                IF SETTREMOLOWAVE_ON
                    cmp  dl, 6
                ELSE
                    IF PATTERNLOOP_ON
                        cmp  dl, 5
                    ELSE
                        cmp  dl, 4
                    ENDIF
                ENDIF
            ENDIF
        ENDIF
    ENDIF
ENDIF
IF FINEPORTAUP_ON
    ja   S2_r
ELSE
    jae  S2_r
ENDIF
donote_do_special:
    lea  r11, S2_TBL
    test ebx, ebx
    jmp  qword ptr [r11 + rdx*8]

S2_TBL:
IF FINEPORTAUP_ON
    dq S2_C1
ENDIF
IF FINEPORTADOWN_ON
    dq S2_C2
ELSE
    dq S2_r
ENDIF
    dq S2_r
IF SETVIBRATOWAVE_ON
    dq S2_C4
ELSE
    dq S2_r
ENDIF
IF SETFINETUNE_ON
    dq S2_C5
ELSE
    dq S2_r
ENDIF
IF PATTERNDELAY_ON
    IF PATTERNLOOP_ON
        dq S2_C6
    ELSE
        dq S2_r
    ENDIF
    IF SETTREMOLOWAVE_ON
        dq S2_C7
    ELSE
        dq S2_r
    ENDIF
    IF SETPANPOSITION16_ON
        dq S2_C8
    ELSE
        dq S2_r
    ENDIF
    dq S2_r
    IF FINEVOLUMESLIDE_ON
        dq S2_C10, S2_C11
    ELSE
        dq S2_r, S2_r
    ENDIF
    dq S2_r
    IF NOTEDELAY_ON
        dq S2_C13
    ELSE
        dq S2_r
    ENDIF
    dq S2_C14
ELSE
    IF NOTEDELAY_ON
        IF PATTERNLOOP_ON
            dq S2_C6
        ELSE
            dq S2_r
        ENDIF
        IF SETTREMOLOWAVE_ON
            dq S2_C7
        ELSE
            dq S2_r
        ENDIF
        IF SETPANPOSITION16_ON
            dq S2_C8
        ELSE
            dq S2_r
        ENDIF
        dq S2_r
        IF FINEVOLUMESLIDE_ON
            dq S2_C10, S2_C11
        ELSE
            dq S2_r, S2_r
        ENDIF
        dq S2_r
        dq S2_C13
    ELSE
        IF FINEVOLUMESLIDE_ON
            IF PATTERNLOOP_ON
                dq S2_C6
            ELSE
                dq S2_r
            ENDIF
            IF SETTREMOLOWAVE_ON
                dq S2_C7
            ELSE
                dq S2_r
            ENDIF
            IF SETPANPOSITION16_ON
                dq S2_C8
            ELSE
                dq S2_r
            ENDIF
            dq S2_r
            dq S2_C10, S2_C11
        ELSE
            IF SETPANPOSITION16_ON
                IF PATTERNLOOP_ON
                    dq S2_C6
                ELSE
                    dq S2_r
                ENDIF
                IF SETTREMOLOWAVE_ON
                    dq S2_C7
                ELSE
                    dq S2_r
                ENDIF
                dq S2_C8
            ELSE
                IF SETTREMOLOWAVE_ON
                    IF PATTERNLOOP_ON
                        dq S2_C6
                    ELSE
                        dq S2_r
                    ENDIF
                    dq S2_C7
                ELSE
                    IF PATTERNLOOP_ON
                        dq S2_C6
                    ENDIF
                ENDIF
            ENDIF
        ENDIF
    ENDIF
ENDIF

IF FINEPORTAUP_ON
S2_C1:
    jz   donote_finepup_ok
    mov  byte ptr [rsi + uF_CHAN_fineportaup-2], bl
donote_finepup_ok:
    movzx eax, byte ptr [rsi + uF_CHAN_fineportaup-2]
    shl  eax, 2
    sub  dword ptr [rsi + uF_CHAN_freq-2], eax
    ret
ENDIF
IF FINEPORTADOWN_ON
S2_C2:
    jz   donote_finepdown_ok
    mov  byte ptr [rsi + uF_CHAN_fineportadown-2], bl
donote_finepdown_ok:
    movzx eax, byte ptr [rsi + uF_CHAN_fineportadown-2]
    shl  eax, 2
    add  dword ptr [rsi + uF_CHAN_freq-2], eax
    ret
ENDIF
IF SETVIBRATOWAVE_ON
S2_C4:
    and  byte ptr [rsi + uF_CHAN_wavecontrol-2], 0F0h
    or   byte ptr [rsi + uF_CHAN_wavecontrol-2], bl
    ret
ENDIF
IF SETFINETUNE_ON
S2_C5:
    mov  rax, qword ptr [rbp+donote_sptr]
    mov  byte ptr [rax + uF_SAMP_finetune], bl
    ret
ENDIF
IF PATTERNLOOP_ON
S2_C6:
    jnz  donote_not_paramy
    mov  rax, qword ptr [rbp+var_mod]
    mov  eax, dword ptr [rax + uF_MOD_row-36]
    mov  dword ptr [rsi + uF_CHAN_patlooprow-2], eax
    ret
donote_not_paramy:
    mov  cl, byte ptr [rsi + uF_CHAN_patloopno-2]
    dec  cl
    jns  donote_patloopno_ok
    mov  ecx, ebx
donote_patloopno_ok:
    mov  byte ptr [rsi + uF_CHAN_patloopno-2], cl
    jz   donote_patloopno_end
    mov  eax, dword ptr [rsi + uF_CHAN_patlooprow-2]
    mov  rcx, qword ptr [rbp+var_mod]
    mov  dword ptr [rcx + uF_MOD_nextrow-36], eax
donote_patloopno_end:
    ret
ENDIF
IF SETTREMOLOWAVE_ON
S2_C7:
    and  byte ptr [rsi + uF_CHAN_wavecontrol-2], 0Fh
    shl  ebx, 4
    or   byte ptr [rsi + uF_CHAN_wavecontrol-2], bl
    ret
ENDIF
IF SETPANPOSITION16_ON
S2_C8:
    shl  ebx, 4
    mov  dword ptr [rsi + uF_CHAN_pan-2], ebx
    or   byte ptr [rsi + uF_CHAN_notectrl-2], FMUSIC_PAN
    ret
ENDIF
IF FINEVOLUMESLIDE_ON
S2_C10:
    neg  ebx
S2_C11:
    jz   donote_finevols_ok
    mov  byte ptr [rsi + uF_CHAN_finevslup-2], bl
donote_finevols_ok:
    movsx eax, byte ptr [rsi + uF_CHAN_finevslup-2]
    sub  dword ptr [rsi + uF_CHAN_volume-2], eax
    ret
ENDIF
IF NOTEDELAY_ON
S2_C13:
    mov  eax, dword ptr [rbp+donote_oldfreq]
    mov  edx, dword ptr [rbp+donote_currtick]
    mov  dword ptr [rsi + uF_CHAN_freq-2], eax
    mov  eax, dword ptr [rbp+donote_oldpan]
    mov  dword ptr [rsi + uF_CHAN_pan-2], eax
    mov  byte ptr [rsi + uF_CHAN_notectrl-2], 0
IF SETVOLUME_ON
ELSE
    mov  dword ptr [rsi + uF_CHAN_volume-2], edx
    ret
ENDIF
ENDIF
IF SETVOLUME_ON
S1_C12:
    mov  dword ptr [rsi + uF_CHAN_volume-2], edx
    ret
ENDIF
IF PATTERNDELAY_ON
S2_C14:
    mov  rcx, qword ptr [rbp+var_mod]
    imul ebx, dword ptr [rcx + uF_MOD_speed-36]
    mov  dword ptr [rcx + uF_MOD_patterndelay-36], ebx
    ret
ENDIF
