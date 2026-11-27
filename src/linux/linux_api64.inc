; LINUX_API64.INC
; ----------------
; uFMOD x64 Linux: common public API (System V ABI).

PUBLIC uFMOD_Jump2Pattern
uFMOD_Jump2Pattern:
    lea  r10, [_mod]
    movzx eax, di
    mov  dword ptr [r10 + uF_MOD_nextrow], 0
    cmp  ax, word ptr [r10 + uF_MOD_numorders]
    sbb  edx, edx
    and  eax, edx
    mov  dword ptr [r10 + uF_MOD_nextorder], eax
    ret

PUBLIC uFMOD_SetVolume
uFMOD_SetVolume:
    cmp  edi, 25
    jbe  setvol_ok
    mov  edi, 25
setvol_ok:
    lea  r10, [vol_scale]
    movzx eax, word ptr [r10 + rdi*2]
    mov  dword ptr [ufmod_vol], eax
    ret

PUBLIC uFMOD_Pause
uFMOD_Pause:
    mov  byte ptr [ufmod_pause_], 1
    ret

PUBLIC uFMOD_Resume
uFMOD_Resume:
    mov  byte ptr [ufmod_pause_], 0
    ret

PUBLIC uFMOD_GetStats
uFMOD_GetStats:
    mov  ecx, 8
    jmp  get_stats_common

PUBLIC uFMOD_GetRowOrder
uFMOD_GetRowOrder:
    mov  ecx, 12
get_stats_common:
    lea  r10, [RealBlock]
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
    lea  rax, [szTtl]
    ret
