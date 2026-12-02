; 16-bit real mode, assembled at offset zero by compare_dos.py. DOS starts
; the game's own CRT. Its call to main enters this probe with the original DS.
; Only the five CALL FAR operands below need edition-specific relocation.
next_case:
    push ds
    push cs
    pop ds
    xor bx, bx
    mov ah, 0x3f
    mov cx, 12
    lea dx, [case_data]
    int 0x21
    pop ds
    jc io_error
    test ax, ax
    jz finished
    cmp ax, 12
    jne io_error

    push word ptr cs:[case_data+6]
    push word ptr cs:[case_data+4]
    push word ptr cs:[case_data+2]
    push word ptr cs:[case_data]
    .byte 0x9a
    .word 0, 0xf101
    add sp, 8
    mov word ptr cs:[result], ax

    push word ptr cs:[case_data+6]
    push word ptr cs:[case_data+4]
    push word ptr cs:[case_data+2]
    push word ptr cs:[case_data]
    .byte 0x9a
    .word 0, 0xf102
    add sp, 8
    mov word ptr cs:[result+2], ax

    push word ptr cs:[case_data]
    .byte 0x9a
    .word 0, 0xf103
    add sp, 2
    mov word ptr cs:[result+4], ax

    mov ax, word ptr cs:[case_data+8]
    mov word ptr [RNG_LO], ax
    mov ax, word ptr cs:[case_data+10]
    mov word ptr [RNG_HI], ax
    .byte 0x9a
    .word 0, 0xf104
    mov word ptr cs:[result+6], ax
    mov ax, word ptr [RNG_LO]
    mov word ptr cs:[result+8], ax
    mov ax, word ptr [RNG_HI]
    mov word ptr cs:[result+10], ax

    push word ptr cs:[case_data+8]
    .byte 0x9a
    .word 0, 0xf105
    add sp, 2
    mov ax, word ptr [RNG_LO]
    mov word ptr cs:[result+12], ax
    mov ax, word ptr [RNG_HI]
    mov word ptr cs:[result+14], ax

    push ds
    push cs
    pop ds
    mov bx, 1
    mov ah, 0x40
    mov cx, 16
    lea dx, [result]
    int 0x21
    pop ds
    jc io_error
    cmp ax, 16
    jne io_error
    jmp next_case
finished:
    mov ax, 0x4c00
    int 0x21
io_error:
    mov ax, 0x4c01
    int 0x21
case_data:
    .zero 12
result:
    .zero 16
