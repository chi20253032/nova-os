; NOVA OS boot: multiboot2 header + 32-bit entry + long mode transition
; The kernel itself is original code; only the bootloader (GRUB) is external.

section .multiboot_header
align 8
header_start:
    dd 0xe85250d6                ; multiboot2 magic
    dd 0                         ; architecture: i386 (protected mode entry)
    dd header_end - header_start ; header length
    dd -(0xe85250d6 + 0 + (header_end - header_start)) ; checksum
    ; framebuffer tag (type 5): request 1024x768x32
    align 8
    dw 5                         ; type
    dw 0                         ; flags
    dd 20                        ; size
    dd 1024                      ; width
    dd 768                       ; height
    dd 32                        ; depth
    ; end tag
    align 8
    dw 0
    dw 0
    dd 8
header_end:

section .bss
align 4096
pml4_table:
    resb 4096
pdpt_table:
    resb 4096
pd_table:
    resb 4096 * 4
align 16
stack_bottom:
    resb 65536                   ; 64 KiB kernel stack
stack_top:

section .rodata
align 8
gdt64:
    dq 0                         ; null
.code: equ $ - gdt64
    dq (1 << 43) | (1 << 44) | (1 << 47) | (1 << 53) ; code: exec, S, present, long
.data: equ $ - gdt64
    dq (1 << 41) | (1 << 44) | (1 << 47)             ; data: write, S, present
.pointer:
    dw $ - gdt64 - 1
    dq gdt64

section .text
bits 32
global _start
extern kernel_main

_start:
    mov esp, stack_top
    mov edi, ebx                 ; save multiboot2 info pointer (arg for kernel_main)
    cmp eax, 0x36d76289
    jne .no_multiboot

    ; --- check CPUID + long mode ---
    pushfd
    pop eax
    mov ecx, eax
    xor eax, 1 << 21
    push eax
    popfd
    pushfd
    pop eax
    push ecx
    popfd
    cmp eax, ecx
    je .no_multiboot
    mov eax, 0x80000000
    cpuid
    cmp eax, 0x80000001
    jb .no_multiboot
    mov eax, 0x80000001
    cpuid
    test edx, 1 << 29            ; LM bit
    jz .no_multiboot

    ; --- build page tables: identity map first 4 GiB with 2 MiB pages ---
    ; (4 GiB so the VBE framebuffer around 0xE0000000 is reachable too)
    ; PML4[0] -> PDPT
    mov eax, pdpt_table
    or eax, 0b11
    mov [pml4_table], eax
    ; PDPT[0..3] -> 4 PD tables
    mov ecx, 0
.map_pdpt:
    mov eax, ecx
    shl eax, 12                  ; ecx * 4096
    add eax, pd_table
    or eax, 0b11
    mov [pdpt_table + ecx * 8], eax
    mov dword [pdpt_table + ecx * 8 + 4], 0
    inc ecx
    cmp ecx, 4
    jne .map_pdpt
    ; PD entries: 2048 x 2 MiB
    mov ecx, 0
.map_pd:
    mov eax, ecx
    shl eax, 21                  ; ecx * 2 MiB (max 0xFFE00000, fits in 32 bits)
    or eax, 0b10000011           ; present, writable, huge page
    mov [pd_table + ecx * 8], eax
    mov dword [pd_table + ecx * 8 + 4], 0
    inc ecx
    cmp ecx, 2048
    jne .map_pd

    ; --- enable paging / PAE / long mode ---
    mov eax, pml4_table
    mov cr3, eax
    mov eax, cr4
    or eax, 1 << 5               ; PAE
    mov cr4, eax
    mov ecx, 0xC0000080          ; EFER MSR
    rdmsr
    or eax, 1 << 8               ; LME
    wrmsr
    mov eax, cr0
    or eax, 1 << 31              ; PG
    or eax, 1 << 1               ; MP
    and eax, ~(1 << 2)           ; clear EM (for SSE)
    mov cr0, eax
    mov eax, cr4
    or eax, 1 << 9               ; OSFXSR
    or eax, 1 << 10              ; OSXMMEXCPT
    mov cr4, eax

    lgdt [gdt64.pointer]
    jmp gdt64.code:long_mode_start

.no_multiboot:
    hlt
    jmp .no_multiboot

bits 64
long_mode_start:
    mov ax, gdt64.data
    mov ss, ax
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov rsp, stack_top
    xor rbp, rbp
    ; rdi already holds the multiboot2 info pointer (zero-extended from edi)
    mov rax, kernel_main
    call rax
.hang:
    cli
    hlt
    jmp .hang
