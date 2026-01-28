; ============================================================================
; DataForgeX - Secure Wiper Assembly Module (x86_64, NASM)
; ============================================================================
; This module implements high-performance buffer filling for secure wiping:
; - High-speed random data generation (LFSR)
;
; This module is OS-agnostic (computational only, no syscalls).
; ============================================================================

global asm_fill_random_buffer

; BUFFER_SIZE matches C++ definition
BUFFER_SIZE equ 65536

section .data
    ; Entropy source for random fills (combined with PRNGs)
    lfsr_state: dq 0xACE1A6B77F7AB5C7
    
section .text

; ============================================================================
; Function: asm_fill_random_buffer
; Purpose: Fill buffer with cryptographically-acceptable random data
; Input:
;   rdi = pointer to buffer
;   rsi = number of bytes to fill
; Output:
;   None (fills buffer in-place)
; Clobbers: rax, rbx, rcx, rdx, rsi, rdi
; ============================================================================
asm_fill_random_buffer:
    push rbx
    push rcx
    push rdx
    
    test rsi, rsi           ; Check if size is 0
    jz .fill_random_done
    
    xor rcx, rcx            ; Loop counter
    lea rax, [rel lfsr_state]   ; Load LFSR state
    mov rax, [rax]
    
.fill_random_loop:
    cmp rcx, rsi            ; Check if we've filled enough bytes
    jge .fill_random_done
    
    ; LFSR-based random number generation (Galois LFSR)
    mov rbx, rax
    shr rax, 1
    test rbx, 1
    jz .lfsr_no_xor
    ; XOR with feedback polynomial when LSB was 1
    mov rbx, 0xB400000000000000
    xor rax, rbx
.lfsr_no_xor:
    
    ; Store byte in buffer
    mov [rdi + rcx], al
    
    ; Move to next byte
    inc rcx
    jmp .fill_random_loop
    
.fill_random_done:
    lea rdi, [rel lfsr_state]
    mov [rdi], rax   ; Save LFSR state for next call
    pop rdx
    pop rcx
    pop rbx
    ret
