; LINUX_ALLOC64.INC
; -----------------
; uFMOD x64 Linux: mmap-backed allocator, memory/file callbacks, lseek.

; ---------------------------------------------------------------- ALLOC
; EAX = bytes -> RAX = pointer or 0.  Blocks are 16-byte aligned.
; Header (32 bytes): +0 next, +8 free bytes, +16 total mmap size.
alloc:
    push rbx
    push r12
    push rsi
    push rdi
    add  eax, 15
    and  eax, -16
    jle  alloc_fail
    mov  r12d, eax                 ; requested size
    mov  rbx, qword [ufmod_heap]
alloc_search:
    test rbx, rbx
    jz   alloc_new
    mov  rcx, qword [rbx+8]        ; free bytes
    cmp  rcx, r12
    jae  alloc_carve
    mov  rbx, qword [rbx]
    jmp  alloc_search
alloc_carve:
    sub  rcx, r12
    mov  qword [rbx+8], rcx
    lea  rax, [rbx+32]
    add  rax, rcx                  ; allocate from the end of the free area
    jmp  alloc_done
alloc_new:
    mov  rsi, r12
    add  rsi, 32
    add  rsi, 4095
    and  rsi, -4096                ; total, page rounded
    xor  edi, edi
    mov  rdx, PROT_READ_WRITE
    mov  r10d, MAP_PRIV_ANON
    mov  r8, -1
    xor  r9d, r9d
    mov  eax, SYS_mmap
    syscall
    cmp  rax, -4096
    ja   alloc_fail
    mov  rcx, qword [ufmod_heap]
    mov  qword [rax], rcx          ; next
    mov  rdx, rsi
    sub  rdx, 32
    sub  rdx, r12                  ; free
    mov  qword [rax+8], rdx
    mov  qword [rax+16], rsi       ; total
    mov  qword [ufmod_heap], rax
    add  rax, 32
    jmp  alloc_done
alloc_fail:
    xor  eax, eax
alloc_done:
    pop  rdi
    pop  rsi
    pop  r12
    pop  rbx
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

; --------------------------------------------------------- FILE CALLBACKS
; RSI = filename
file_open:
    push rbx
    push rsi
    push rdi
    mov  rbx, rsi
    mov  rdi, rbx
    xor  esi, esi                  ; O_RDONLY
    xor  edx, edx                  ; mode
    mov  eax, SYS_open
    syscall
    cmp  rax, -4096
    jbe  file_open_ok
    xor  eax, eax                  ; mark failure
file_open_ok:
    mov  qword ptr [hFile], rax
    mov  dword ptr [mmf_len], -1
    mov  dword ptr [mmf_pos], 0
    mov  dword ptr [mmf_cache], 1  ; force the first read to fill the cache
    pop  rdi
    pop  rsi
    pop  rbx
    ret

; ECX = file offset, RDI = buffer, RSI = byte count
do_fread:
    push rbx
    push r12
    push rdi
    push rsi
    mov  rbx, rdi
    mov  r12, rsi
    mov  rdi, qword ptr [hFile]
    mov  esi, ecx                  ; offset
    xor  edx, edx                  ; SEEK_SET
    mov  eax, SYS_lseek
    syscall
    mov  rdi, qword ptr [hFile]
    mov  rsi, rbx
    mov  rdx, r12
    mov  eax, SYS_read
    syscall
    pop  rsi
    pop  rdi
    pop  r12
    pop  rbx
    ret

; RAX = buffer, EDX = size
file_read:
    push rbx
    push rbp
    push rsi
    push rdi
    mov  rdi, rax
    sub  rsp, 8                    ; align for do_fread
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
    lea  rsi, [MixBuf]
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
    lea  rdi, [MixBuf]
    call do_fread
    pop  rdx
    pop  rdi
    jmp  file_read_begin

file_close:
    push rdi
    mov  rdi, qword ptr [hFile]
    test rdi, rdi
    jz   file_close_R
    mov  eax, SYS_close
    syscall
    mov  qword ptr [hFile], 0
file_close_R:
    pop  rdi
    ret

; --------------------------------------------------------------- LSEEK
; EAX = pos, ECX = org, ZF = (org == 0)
uFMOD_lseek:
    lea  rdx, [mmf_pos]
    jz   lseek_mem_ok
    add  eax, dword ptr [rdx]
lseek_mem_ok:
    test eax, eax
    js   lseek_R
    cmp  eax, dword ptr [mmf_len]
    ja   lseek_R
    mov  dword ptr [rdx], eax
lseek_R:
    ret
