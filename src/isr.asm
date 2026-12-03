; NOVA OS interrupt stubs (x86_64)
bits 64
section .text

global timer_isr
global keyboard_isr
global mouse_isr
global exception_isr
extern schedule_from_irq
extern keyboard_handler_c
extern mouse_handler_c
extern exception_handler_c

; Timer IRQ: save all regs, ask the scheduler for the next stack, restore.
; Push order (first pushed = highest address): rax rcx rdx rbx rbp rsi rdi r8..r15
timer_isr:
    push rax
    push rcx
    push rdx
    push rbx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    mov rdi, rsp
    call schedule_from_irq
    mov rsp, rax
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    pop rdx
    pop rcx
    pop rax
    iretq

%macro SIMPLE_ISR 1
    push rax
    push rcx
    push rdx
    push rbx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    call %1
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    pop rdx
    pop rcx
    pop rax
    iretq
%endmacro

keyboard_isr:
    SIMPLE_ISR keyboard_handler_c

mouse_isr:
    SIMPLE_ISR mouse_handler_c

exception_isr:
    cli
    call exception_handler_c
.hang:
    hlt
    jmp .hang
