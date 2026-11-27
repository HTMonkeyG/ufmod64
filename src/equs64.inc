; EQUS64.INC
; ----------
; uFMOD x64 port - structure and constant definitions.
;
; Pointer fields are 8 bytes and are placed after the file-mirrored
; part of each structure, so the raw XM header/sample/instrument
; blocks can still be read straight into the structures.
;
; uF_MOD keeps the XM header layout (offsets 0..335) because the
; loader reads uF_MOD_size bytes of the XM header directly into _mod.
; The runtime pointer fields moved to the end (336..367).

; ---------------------------------------------------------------- SAMPLE
; The first 20 bytes mirror the XM sample header and are copied
; verbatim by the loader. uF_SAMP_buff follows at an 8-byte boundary.
uF_SAMP__length   EQU 0    ; sample length (in samples)
uF_SAMP_loopstart EQU 4
uF_SAMP_looplen   EQU 8
uF_SAMP_defvol    EQU 12
uF_SAMP_finetune  EQU 13
uF_SAMP_bytes     EQU 14   ; b0-1 loop type, b4 16-bit flag
uF_SAMP_defpan    EQU 15
uF_SAMP_relative  EQU 16
uF_SAMP_Resved    EQU 17
uF_SAMP_loopmode  EQU 18
uF_SAMP__align    EQU 19
uF_SAMP_buff      EQU 24   ; QWORD: pointer to 16-bit sample data
uF_SAMP_size      EQU 32

; --------------------------------------------------------------- CHANNEL
; Runtime-only structure.  Two of these form a swap pair.
FSOUND_CHANNEL_actualvolume     EQU 0
FSOUND_CHANNEL_actualpan        EQU 4
FSOUND_CHANNEL_fsampleoffset    EQU 8
FSOUND_CHANNEL_leftvolume       EQU 12
FSOUND_CHANNEL_rightvolume      EQU 16
FSOUND_CHANNEL_mixpos           EQU 20
FSOUND_CHANNEL_speedlo          EQU 24
FSOUND_CHANNEL_speedhi          EQU 28
FSOUND_CHANNEL_ramp_LR_target   EQU 32
FSOUND_CHANNEL_ramp_leftspeed   EQU 36
FSOUND_CHANNEL_ramp_rightspeed  EQU 40
                                ; 44..47 padding
FSOUND_CHANNEL_fsptr            EQU 48   ; QWORD: FSOUND_SAMPLE pointer
FSOUND_CHANNEL_mixposlo         EQU 56
FSOUND_CHANNEL_ramp_leftvolume  EQU 60
FSOUND_CHANNEL_ramp_rightvolume EQU 64
FSOUND_CHANNEL_ramp_count       EQU 68
FSOUND_CHANNEL_speeddir         EQU 70
FSOUND_CHANNEL_size             EQU 72

; ------------------------------------------------------------------ NOTE
uF_NOTE_unote   EQU 0
uF_NOTE_number  EQU 1
uF_NOTE_uvolume EQU 2
uF_NOTE_effect  EQU 3
uF_NOTE_eparam  EQU 4
uF_NOTE_size    EQU 5

; ----------------------------------------------------------------- STATS
uF_STATS_L_vol   EQU 0
uF_STATS_R_vol   EQU 2
uF_STATS_s_row   EQU 4
uF_STATS_s_order EQU 6
uF_STATS_size    EQU 8

; --------------------------------------------------------------- PATTERN
uF_PAT_rows        EQU 0    ; WORD
uF_PAT_patternsize EQU 2    ; WORD
uF_PAT_data        EQU 8    ; QWORD: pointer to FMUSIC_NOTE array
uF_PAT_size        EQU 16

; ------------------------------------------------------------- INSTRUMENT
; The 16 sample pointers are widened to 8 bytes; the 208-byte block
; that follows mirrors the XM instrument block exactly (96 keymap
; bytes, 48 volume points, 48 pan points, 16 scalar bytes).
uF_INST_sample       EQU 0    ; 16 QWORDs
uF_INST_keymap       EQU 128  ; 96 bytes
uF_INST_VOLPoints    EQU 224  ; 48 bytes
uF_INST_PANPoints    EQU 272  ; 48 bytes
uF_INST_VOLnumpoints EQU 320
uF_INST_PANnumpoints EQU 321
uF_INST_VOLsustain   EQU 322
uF_INST_VOLLoopStart EQU 323
uF_INST_VOLLoopEnd   EQU 324
uF_INST_PANsustain   EQU 325
uF_INST_PANLoopStart EQU 326
uF_INST_PANLoopEnd   EQU 327
uF_INST_VOLtype      EQU 328
uF_INST_PANtype      EQU 329
uF_INST_VIBtype      EQU 330
uF_INST_VIBsweep     EQU 331
uF_INST_iVIBdepth    EQU 332
uF_INST_VIBrate      EQU 333
uF_INST_VOLfade      EQU 334  ; WORD
uF_INST_size         EQU 336

; ---------------------------------------------------------- MOD CHANNEL
; Runtime-only; all fields after cptr shifted by +8 (cptr is a QWORD).
uF_CHAN_note          EQU 0
uF_CHAN_samp          EQU 1
uF_CHAN_notectrl      EQU 2
uF_CHAN_inst          EQU 3
uF_CHAN_cptr          EQU 8    ; QWORD: FSOUND_CHANNEL pointer
uF_CHAN_freq          EQU 16
uF_CHAN_volume        EQU 20
uF_CHAN_voldelta      EQU 24
uF_CHAN_freqdelta     EQU 28
uF_CHAN_pan           EQU 32
uF_CHAN_envvoltick    EQU 36
uF_CHAN_envvolpos     EQU 40
uF_CHAN_envvoldelta   EQU 44
uF_CHAN_envpantick    EQU 48
uF_CHAN_envpanpos     EQU 52
uF_CHAN_envpandelta   EQU 56
uF_CHAN_ivibsweeppos  EQU 60
uF_CHAN_ivibpos       EQU 64
uF_CHAN_keyoff        EQU 68
uF_CHAN_envvolstopped EQU 70
uF_CHAN_envpanstopped EQU 71
uF_CHAN_envvolfrac    EQU 72
uF_CHAN_envvol        EQU 76
uF_CHAN_fadeoutvol    EQU 80
uF_CHAN_envpanfrac    EQU 84
uF_CHAN_envpan        EQU 88
uF_CHAN_period        EQU 92
uF_CHAN_sampleoffset  EQU 96
uF_CHAN_portatarget   EQU 100
uF_CHAN_patloopno     EQU 104
uF_CHAN_patlooprow    EQU 108
uF_CHAN_realnote      EQU 112
uF_CHAN_recenteffect  EQU 113
uF_CHAN_portaupdown   EQU 114
;uF_CHAN_unused       EQU 115
uF_CHAN_xtraportadown EQU 116
uF_CHAN_xtraportaup   EQU 117
uF_CHAN_volslide      EQU 118
uF_CHAN_panslide      EQU 119
uF_CHAN_retrigx       EQU 120
uF_CHAN_retrigy       EQU 121
uF_CHAN_portaspeed    EQU 122
uF_CHAN_vibpos        EQU 123
uF_CHAN_vibspeed      EQU 124
uF_CHAN_vibdepth      EQU 125
uF_CHAN_tremolopos    EQU 126
uF_CHAN_tremolospeed  EQU 127
uF_CHAN_tremolodepth  EQU 128
uF_CHAN_tremorpos     EQU 129
uF_CHAN_tremoron      EQU 130
uF_CHAN_tremoroff     EQU 131
uF_CHAN_wavecontrol   EQU 132
uF_CHAN_finevslup     EQU 133
uF_CHAN_fineportaup   EQU 134
uF_CHAN_fineportadown EQU 135
uF_CHAN_size          EQU 136

; ------------------------------------------------------------------- MOD
; Offsets 0..335 MUST stay identical to the XM file header, because
; LoadXM reads uF_MOD_size bytes of the header directly into _mod.
uF_MOD_pattern              EQU 336  ; QWORD (runtime, appended)
uF_MOD_instrument           EQU 344  ; QWORD
uF_MOD_mixer_samplesleft    EQU 8
uF_MOD_globalvolume         EQU 12
uF_MOD_tick                 EQU 16
uF_MOD_speed                EQU 20
uF_MOD_order                EQU 24
uF_MOD_row                  EQU 28
uF_MOD_patterndelay         EQU 32
uF_MOD_nextorder            EQU 36
uF_MOD_nextrow              EQU 40
uF_MOD_unused1              EQU 44
uF_MOD_numchannels          EQU 48
uF_MOD_Channels             EQU 352  ; QWORD (runtime, appended)
uF_MOD_uFMOD_Ch             EQU 360  ; QWORD (runtime, appended)
uF_MOD_mixer_samplespertick EQU 60
uF_MOD_numorders            EQU 64
uF_MOD_restart              EQU 66
uF_MOD_numchannels_xm       EQU 68
uF_MOD_globalvsl            EQU 69
uF_MOD_numpatternsmem       EQU 70
uF_MOD_numinsts             EQU 72
uF_MOD_flags                EQU 74
uF_MOD_defaultspeed         EQU 76
uF_MOD_defaultbpm           EQU 78
uF_MOD_orderlist            EQU 80   ; 256 bytes
uF_MOD_size                 EQU 336  ; bytes of XM header to read
uF_MOD_alloc                EQU 368  ; full in-memory size

XM_MEMORY                 EQU 1
XM_FILE                   EQU 2
XM_NOLOOP                 EQU 8
XM_SUSPENDED              EQU 16
FMUSIC_ENVELOPE_SUSTAIN   EQU 2
FMUSIC_ENVELOPE_LOOP      EQU 4
FMUSIC_FREQ               EQU 1
FMUSIC_VOLUME             EQU 2
FMUSIC_PAN                EQU 4
FMUSIC_TRIGGER            EQU 8
FMUSIC_VOLUME_OR_FREQ     EQU 3
FMUSIC_VOLUME_OR_PAN      EQU 6
FMUSIC_VOL_OR_FREQ_OR_TR  EQU 11
FMUSIC_FREQ_OR_TRIGGER    EQU 9
NOT_FMUSIC_TRIGGER        EQU 0F7h
NOT_FMUSIC_TRIGGER_OR_FRQ EQU 0F6h

; FMUSIC_XMCOMMANDS enum:
FMUSIC_XM_PORTAUP         EQU 1
FMUSIC_XM_PORTADOWN       EQU 2
FMUSIC_XM_PORTATO         EQU 3
FMUSIC_XM_VIBRATO         EQU 4
FMUSIC_XM_PORTATOVOLSLIDE EQU 5
FMUSIC_XM_VIBRATOVOLSLIDE EQU 6
FMUSIC_XM_TREMOLO         EQU 7
FMUSIC_XM_SETPANPOSITION  EQU 8
FMUSIC_XM_SETSAMPLEOFFSET EQU 9
FMUSIC_XM_VOLUMESLIDE     EQU 10
FMUSIC_XM_PATTERNJUMP     EQU 11
FMUSIC_XM_SETVOLUME       EQU 12
FMUSIC_XM_PATTERNBREAK    EQU 13
FMUSIC_XM_SPECIAL         EQU 14
FMUSIC_XM_SETSPEED        EQU 15
FMUSIC_XM_SETGLOBALVOLUME EQU 16
FMUSIC_XM_GLOBALVOLSLIDE  EQU 17
FMUSIC_XM_KEYOFF          EQU 20
FMUSIC_XM_PANSLIDE        EQU 25
FMUSIC_XM_MULTIRETRIG     EQU 27
FMUSIC_XM_TREMOR          EQU 29
FMUSIC_XM_EXTRAFINEPORTA  EQU 33

; FMUSIC_XMCOMMANDSSPECIAL enum:
FMUSIC_XM_FINEPORTAUP      EQU 1
FMUSIC_XM_FINEPORTADOWN    EQU 2
FMUSIC_XM_SETGLISSANDO     EQU 3
FMUSIC_XM_SETVIBRATOWAVE   EQU 4
FMUSIC_XM_SETFINETUNE      EQU 5
FMUSIC_XM_PATTERNLOOP      EQU 6
FMUSIC_XM_SETTREMOLOWAVE   EQU 7
FMUSIC_XM_SETPANPOSITION16 EQU 8
FMUSIC_XM_RETRIG           EQU 9
FMUSIC_XM_NOTECUT          EQU 12
FMUSIC_XM_NOTEDELAY        EQU 13
FMUSIC_XM_PATTERNDELAY     EQU 14

FSOUND_Block      EQU 10
fragmentsmask     EQU 0Fh
FSOUND_BlockSize  EQU 1024
totalblocks       EQU (fragmentsmask+1)
FSOUND_BufferSize EQU (FSOUND_BlockSize)*totalblocks
