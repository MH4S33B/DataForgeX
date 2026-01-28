; ============================================================================
; DataForgeX - Data Recovery (Carving) Assembly Module (x86_64, NASM, Linux)
; ============================================================================
; This module implements fast file carving by signature scanning:
; - Reads raw disk/partition data
; - Searches for magic bytes of common file types
; - Carves out file data between header/footer signatures
; - Supports: JPG, PNG, PDF, ZIP, ELF, EXE, DOCX
;
; Core operations use raw syscalls: open, read, lseek64, close
; ============================================================================

global scan_disk_for_signatures
global carve_file_from_buffer
global get_file_type_from_signature
global find_next_signature

; Syscall numbers
SYS_OPEN    equ 2
SYS_CLOSE   equ 3
SYS_LSEEK   equ 8
SYS_READ    equ 0
SYS_WRITE   equ 1

; Open flags
O_RDONLY    equ 0
O_RDWR      equ 2

; Seek constants
SEEK_SET    equ 0
SEEK_CUR    equ 1
SEEK_END    equ 2

; Signature search constants
SECTOR_SIZE equ 512
SCAN_BUFFER_SIZE equ 1048576   ; 1MB buffer for disk scanning
SIGNATURE_SEARCH_WINDOW equ 512 ; Look for signatures in 512-byte windows

; ============================================================================
; FILE SIGNATURES (magic bytes)
; ============================================================================
; JPEG: FF D8 FF
; PNG:  89 50 4E 47 (89 'P' 'N' 'G')
; PDF:  25 50 44 46 ('%' 'P' 'D' 'F')
; ZIP:  50 4B 03 04 ('P' 'K' \003 \004)
; ELF:  7F 45 4C 46 (\x7F 'E' 'L' 'F')
; DOCX/XLSX: 50 4B 03 04 (same as ZIP, distinguish by .rels)
; DOCX footer: 50 4B 05 06 ('P' 'K' \005 \006)

section .data
    ; Signature database
    sig_jpeg:       db 0xFF, 0xD8, 0xFF
    sig_jpeg_len    equ 3
    
    sig_png:        db 0x89, 0x50, 0x4E, 0x47
    sig_png_len     equ 4
    
    sig_pdf:        db 0x25, 0x50, 0x44, 0x46  ; '%PDF'
    sig_pdf_len     equ 4
    
    sig_zip:        db 0x50, 0x4B, 0x03, 0x04  ; 'PK\003\004'
    sig_zip_len     equ 4
    
    sig_elf:        db 0x7F, 0x45, 0x4C, 0x46  ; \x7F'ELF'
    sig_elf_len     equ 4
    
    sig_pe_exe:     db 0x4D, 0x5A               ; 'MZ' (Windows PE)
    sig_pe_exe_len  equ 2
    
    sig_zip_end:    db 0x50, 0x4B, 0x05, 0x06  ; 'PK\005\006' (ZIP end)
    sig_zip_end_len equ 4
    
    ; File type identifiers
    FILETYPE_JPEG   equ 1
    FILETYPE_PNG    equ 2
    FILETYPE_PDF    equ 3
    FILETYPE_ZIP    equ 4
    FILETYPE_ELF    equ 5
    FILETYPE_PE_EXE equ 6
    FILETYPE_UNKNOWN equ 0
    
    lfsr_state: dq 0xACE1A6B77F7AB5C7

section .bss
    ; Large buffer for disk scan operations
    disk_scan_buffer: resb SCAN_BUFFER_SIZE
    
    ; Result structure for found files
    found_files_count: resq 1
    found_offset: resq 1
    found_type: resq 1
    found_size: resq 1
    
    io_buffer: resb SCAN_BUFFER_SIZE
    BUFFER_SIZE equ SCAN_BUFFER_SIZE

section .text

; ============================================================================
; Function: find_next_signature
; Purpose: Find next file signature in a buffer
; Input:
;   rdi = pointer to buffer to search
;   rsi = buffer size
;   rdx = start position in buffer
;   rcx = signature to search for (function pointer or embedded)
; Output:
;   rax = offset of signature (-1 if not found)
;
; This is a helper that searches for any signature in a buffer
; ============================================================================
find_next_signature:
    push rbx
    push rcx
    push rdx
    
    ; rdi = buffer, rsi = size, rdx = start pos
    ; Search for 0xFF 0xD8 0xFF (JPEG header)
    
    cmp rdx, rsi
    jge .sig_not_found
    
.sig_search_loop:
    mov al, [rdi + rdx]     ; Load byte from buffer
    cmp al, 0xFF
    je .potential_sig
    
    inc rdx
    cmp rdx, rsi
    jl .sig_search_loop
    jmp .sig_not_found
    
.potential_sig:
    ; Check if we have room for full signature
    lea rax, [rdx + 2]
    cmp rax, rsi
    jge .sig_search_loop
    
    mov al, [rdi + rdx + 1]
    cmp al, 0xD8
    jne .sig_search_loop
    
    mov al, [rdi + rdx + 2]
    cmp al, 0xFF
    jne .sig_search_loop
    
    ; Found JPEG signature
    mov rax, rdx
    pop rdx
    pop rcx
    pop rbx
    ret
    
.sig_not_found:
    mov rax, -1
    pop rdx
    pop rcx
    pop rbx
    ret

; ============================================================================
; Function: get_file_type_from_signature
; Purpose: Identify file type based on magic bytes
; Input:
;   rdi = pointer to byte buffer (at least 4 bytes)
; Output:
;   rax = FILETYPE_* constant
;
; Checks signatures in order of likelihood
; ============================================================================
get_file_type_from_signature:
    mov al, [rdi]           ; First byte
    mov bl, [rdi + 1]       ; Second byte
    mov cl, [rdi + 2]       ; Third byte
    mov dl, [rdi + 3]       ; Fourth byte
    
    ; Check ELF (0x7F 'E' 'L' 'F')
    cmp al, 0x7F
    jne .check_pdf
    cmp bl, 0x45            ; 'E'
    jne .check_pdf
    cmp cl, 0x4C            ; 'L'
    jne .check_pdf
    cmp dl, 0x46            ; 'F'
    jne .check_pdf
    mov rax, FILETYPE_ELF
    ret
    
.check_pdf:
    ; Check PDF (0x25 '%' 'P' 'D' 'F')
    cmp al, 0x25            ; '%'
    jne .check_png
    cmp bl, 0x50            ; 'P'
    jne .check_png
    cmp cl, 0x44            ; 'D'
    jne .check_png
    cmp dl, 0x46            ; 'F'
    jne .check_png
    mov rax, FILETYPE_PDF
    ret
    
.check_png:
    ; Check PNG (0x89 'P' 'N' 'G')
    cmp al, 0x89
    jne .check_zip
    cmp bl, 0x50            ; 'P'
    jne .check_zip
    cmp cl, 0x4E            ; 'N'
    jne .check_zip
    cmp dl, 0x47            ; 'G'
    jne .check_zip
    mov rax, FILETYPE_PNG
    ret
    
.check_zip:
    ; Check ZIP (0x50 'K' 0x03 0x04)
    cmp al, 0x50            ; 'P'
    jne .check_exe
    cmp bl, 0x4B            ; 'K'
    jne .check_exe
    cmp cl, 0x03
    jne .check_exe
    cmp dl, 0x04
    jne .check_exe
    mov rax, FILETYPE_ZIP
    ret
    
.check_exe:
    ; Check PE EXE (0x4D 'Z')
    cmp al, 0x4D            ; 'M'
    jne .check_jpeg
    cmp bl, 0x5A            ; 'Z'
    jne .check_jpeg
    mov rax, FILETYPE_PE_EXE
    ret
    
.check_jpeg:
    ; Check JPEG (0xFF 0xD8 0xFF)
    cmp al, 0xFF
    jne .unknown_type
    cmp bl, 0xD8
    jne .unknown_type
    cmp cl, 0xFF
    jne .unknown_type
    mov rax, FILETYPE_JPEG
    ret
    
.unknown_type:
    xor rax, rax            ; FILETYPE_UNKNOWN
    ret

; ============================================================================
; Function: carve_file_from_buffer
; Purpose: Extract file data from buffer based on signature and type
; Input:
;   rdi = pointer to buffer containing file data
;   rsi = buffer size (total available)
;   rdx = offset in buffer where file starts
;   rcx = file type (FILETYPE_*)
; Output:
;   rax = estimated file size (0 if unable to determine)
;
; For most formats, we scan for end signatures or use heuristics:
; - PNG: reads chunk headers to find end
; - PDF: looks for 'endstream' or 'endobj' markers
; - ZIP: looks for central directory signature or end records
; - JPEG: looks for EOI marker (0xFF 0xD9)
; - ELF: reads ELF header to get file size
; ============================================================================
carve_file_from_buffer:
    push rbx
    push rcx
    push rdx
    
    mov r8, rdx             ; Start offset
    mov r9, rcx             ; File type
    
    ; Switch on file type
    cmp r9, FILETYPE_JPEG
    je .carve_jpeg
    cmp r9, FILETYPE_PNG
    je .carve_png
    cmp r9, FILETYPE_PDF
    je .carve_pdf
    cmp r9, FILETYPE_ZIP
    je .carve_zip
    cmp r9, FILETYPE_ELF
    je .carve_elf
    
    ; Default: return unknown size
    mov rax, 0
    pop rdx
    pop rcx
    pop rbx
    ret
    
.carve_jpeg:
    ; JPEG: Find EOI marker (0xFF 0xD9)
    mov r10, r8             ; Current position
    
.jpeg_search_loop:
    cmp r10, rsi
    jge .jpeg_not_found
    
    mov al, [rdi + r10]
    cmp al, 0xFF
    jne .jpeg_next
    
    cmp r10, rsi
    jge .jpeg_next
    
    mov al, [rdi + r10 + 1]
    cmp al, 0xD9
    je .jpeg_found
    
.jpeg_next:
    inc r10
    jmp .jpeg_search_loop
    
.jpeg_found:
    mov rax, r10
    sub rax, r8
    add rax, 2              ; Include 0xFF 0xD9
    pop rdx
    pop rcx
    pop rbx
    ret
    
.jpeg_not_found:
    ; Return reasonable estimate
    mov rax, rsi
    sub rax, r8
    cmp rax, 1048576        ; Cap at 1MB if not found
    jle .jpeg_ret
    mov rax, 1048576
.jpeg_ret:
    pop rdx
    pop rcx
    pop rbx
    ret
    
.carve_png:
    ; PNG: Read IHDR chunk to estimate size
    ; PNG chunks: 4 bytes length + 4 bytes type + data + 4 bytes CRC
    ; IEND marker at end (type = 0x49454E44)
    mov r10, r8
    add r10, 8              ; Skip signature
    
.png_find_iend:
    cmp r10, rsi
    jge .png_estimate
    
    ; Read 4-byte chunk type at r10+4
    mov eax, [rdi + r10 + 4]
    
    ; Check for IEND (0x44454E49 = 'IEND')
    cmp eax, 0x44454E49
    jne .png_next_chunk
    
    ; Found IEND, calculate size
    mov rax, r10
    sub rax, r8
    add rax, 12             ; 4 length + 4 type + 4 CRC
    pop rdx
    pop rcx
    pop rbx
    ret
    
.png_next_chunk:
    ; Read chunk length (big-endian at r10)
    mov eax, [rdi + r10]
    bswap eax               ; Convert to little-endian
    
    add r10, 12             ; 4 (length) + 4 (type) + 4 (CRC)
    add r10, rax            ; Skip chunk data
    jmp .png_find_iend
    
.png_estimate:
    mov rax, rsi
    sub rax, r8
    cmp rax, 10485760       ; Cap at 10MB
    jle .png_ret
    mov rax, 10485760
.png_ret:
    pop rdx
    pop rcx
    pop rbx
    ret
    
.carve_pdf:
    ; PDF: Look for 'startxref' keyword near end
    mov r10, rsi
    cmp r10, 512
    jle .pdf_estimate
    
    sub r10, 512            ; Search last 512 bytes
    mov r11, rsi
    
.pdf_search_xref:
    cmp r10, r8
    jl .pdf_estimate
    
    mov al, [rdi + r10]
    cmp al, 's'             ; 's' in 'startxref'
    jne .pdf_skip
    
    mov al, [rdi + r10 + 1]
    cmp al, 't'
    jne .pdf_skip
    
    mov al, [rdi + r10 + 5]
    cmp al, 'e'
    jne .pdf_skip
    
    ; Found probable PDF end
    mov rax, r11
    sub rax, r8
    pop rdx
    pop rcx
    pop rbx
    ret
    
.pdf_skip:
    dec r10
    jmp .pdf_search_xref
    
.pdf_estimate:
    mov rax, rsi
    sub rax, r8
    ; Use cmp with immediate value instead of mov for large value
    cmp rax, 104857600      ; 100MB limit
    jle .pdf_ret
    mov rax, 104857600
.pdf_ret:
    pop rdx
    pop rcx
    pop rbx
    ret
    
.carve_zip:
    ; ZIP: Find end of central directory record (0x504B0506 'PK\005\006')
    mov r10, rsi
    cmp r10, 512
    jle .zip_estimate
    
    sub r10, 512            ; Search last 512 bytes
    
.zip_search_eocd:
    cmp r10, r8
    jl .zip_estimate
    
    mov eax, [rdi + r10]
    cmp al, 0x50
    jne .zip_skip
    cmp byte [rdi + r10 + 1], 0x4B
    jne .zip_skip
    cmp byte [rdi + r10 + 2], 0x05
    jne .zip_skip
    cmp byte [rdi + r10 + 3], 0x06
    jne .zip_skip
    
    ; Found EOCD
    mov rax, r10
    sub rax, r8
    add rax, 22             ; Minimum EOCD size
    pop rdx
    pop rcx
    pop rbx
    ret
    
.zip_skip:
    dec r10
    jmp .zip_search_eocd
    
.zip_estimate:
    mov rax, rsi
    sub rax, r8
    ; Use explicit unsigned hex value instead of signed dword
    cmp rax, 0xFFFFFFFF     ; Cap at 4GB (as unsigned)
    jle .zip_ret
    mov rax, 0xFFFFFFFF
.zip_ret:
    pop rdx
    pop rcx
    pop rbx
    ret
    
.carve_elf:
    ; ELF: Read e_shoff field to determine size
    ; e_shoff is at offset 0x20 (32 bytes) for 64-bit ELF
    mov rax, [rdi + r8 + 0x20]
    add rax, 64             ; Add some buffer
    
    pop rdx
    pop rcx
    pop rbx
    ret

; ============================================================================
; Function: scan_disk_for_signatures
; Purpose: Scan disk/partition for recoverable files
; Input:
;   rdi = pointer to device path string (e.g., "/dev/sda1")
;   rsi = scan start position (bytes)
;   rdx = scan length (bytes, -1 for all)
; Output:
;   rax = number of files found
;
; This performs a full disk scan looking for file signatures.
; Results are stored in found_files_count, found_offset, found_type, found_size
; ============================================================================
scan_disk_for_signatures:
    push rbx
    push r12
    push r13
    push r14
    push r15
    
    mov r12, rdi            ; Device path
    mov r13, rsi            ; Start position
    mov r14, rdx            ; Scan length
    
    ; ---- Open disk device ----
    mov rax, SYS_OPEN
    mov rdi, r12
    mov rsi, O_RDONLY
    xor rdx, rdx
    syscall
    
    cmp rax, 0
    jl .scan_error
    
    mov rbx, rax            ; fd
    
    ; ---- Seek to start position ----
    mov rax, SYS_LSEEK
    mov rdi, rbx
    mov rsi, r13
    mov rdx, SEEK_SET
    syscall
    
    xor r15, r15            ; File count
    mov r11, 0              ; Current position
    
.scan_loop:
    ; Check if we've scanned enough
    cmp r14, 0xFFFFFFFFFFFFFFFF
    je .scan_no_limit
    cmp r11, r14
    jge .scan_done
    
.scan_no_limit:
    ; Read sector
    mov rax, SYS_READ
    mov rdi, rbx
    lea rsi, [disk_scan_buffer]
    mov rdx, SCAN_BUFFER_SIZE
    syscall
    
    cmp rax, 0              ; Check for EOF
    jle .scan_done
    
    ; Now scan buffer for signatures
    mov r8, 0               ; Offset in buffer
    
.scan_buffer_loop:
    cmp r8, rax
    jge .scan_next_buffer
    
    ; Check for JPEG
    cmp byte [disk_scan_buffer + r8], 0xFF
    jne .check_png_sig
    cmp byte [disk_scan_buffer + r8 + 1], 0xD8
    jne .check_png_sig
    cmp byte [disk_scan_buffer + r8 + 2], 0xFF
    jne .check_png_sig
    
    mov [found_offset], r8
    mov [found_type], qword FILETYPE_JPEG
    inc r15
    jmp .scan_continue
    
.check_png_sig:
    cmp byte [disk_scan_buffer + r8], 0x89
    jne .check_pdf_sig
    cmp byte [disk_scan_buffer + r8 + 1], 0x50
    jne .check_pdf_sig
    cmp byte [disk_scan_buffer + r8 + 2], 0x4E
    jne .check_pdf_sig
    cmp byte [disk_scan_buffer + r8 + 3], 0x47
    jne .check_pdf_sig
    
    mov [found_offset], r8
    mov [found_type], qword FILETYPE_PNG
    inc r15
    jmp .scan_continue
    
.check_pdf_sig:
    cmp byte [disk_scan_buffer + r8], 0x25
    jne .check_zip_sig
    cmp byte [disk_scan_buffer + r8 + 1], 0x50
    jne .check_zip_sig
    cmp byte [disk_scan_buffer + r8 + 2], 0x44
    jne .check_zip_sig
    cmp byte [disk_scan_buffer + r8 + 3], 0x46
    jne .check_zip_sig
    
    mov [found_offset], r8
    mov [found_type], qword FILETYPE_PDF
    inc r15
    jmp .scan_continue
    
.check_zip_sig:
    cmp byte [disk_scan_buffer + r8], 0x50
    jne .check_elf_sig
    cmp byte [disk_scan_buffer + r8 + 1], 0x4B
    jne .check_elf_sig
    cmp byte [disk_scan_buffer + r8 + 2], 0x03
    jne .check_elf_sig
    cmp byte [disk_scan_buffer + r8 + 3], 0x04
    jne .check_elf_sig
    
    mov [found_offset], r8
    mov [found_type], qword FILETYPE_ZIP
    inc r15
    jmp .scan_continue
    
.check_elf_sig:
    cmp byte [disk_scan_buffer + r8], 0x7F
    jne .scan_continue
    cmp byte [disk_scan_buffer + r8 + 1], 0x45
    jne .scan_continue
    cmp byte [disk_scan_buffer + r8 + 2], 0x4C
    jne .scan_continue
    cmp byte [disk_scan_buffer + r8 + 3], 0x46
    jne .scan_continue
    
    mov [found_offset], r8
    mov [found_type], qword FILETYPE_ELF
    inc r15
    
.scan_continue:
    inc r8
    jmp .scan_buffer_loop
    
.scan_next_buffer:
    add r11, rax
    jmp .scan_loop
    
.scan_done:
    mov rax, SYS_CLOSE
    mov rdi, rbx
    syscall
    
    mov rax, r15            ; Return file count
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    ret
    
.scan_error:
    mov rax, -1
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    ret

