; Test entry called by the original initialized CRT. Read a scripted series
; of memory writes, original far calls and memory reads from redirected stdin.
; A selector of 0xffff selects DGROUP. Opcode flag 0x100 loads the target
; segment from a relocated DGROUP word.
    mov word ptr cs:[game_ds], ds
next:
    push cs
    pop ds
    mov dx, cmd
    mov cx, 8
    xor bx, bx
    mov ah, 0x3f
    int 0x21
    jc failed
    or ax, ax
    jz finished
    cmp ax, 8
    jne failed
    mov ax, word ptr [cmd+2]
    mov si, word ptr [cmd+4]
    mov cx, word ptr [cmd+6]
    mov di, word ptr [cmd]
    mov ds, word ptr cs:[game_ds]
    cmp ax, 0xffff
    je use_ds
    test di, 0x100
    jnz use_segment_word
    mov bx, cs
    sub bx, DRIVER_SEG
    add ax, bx
    jmp selected
use_ds:
    mov ax, ds
    jmp selected
use_segment_word:
    mov bx, ax
    mov ax, word ptr [bx]
selected:
    and di, 0xff
    mov es, ax
    cmp di, 1
    je write_memory
    cmp di, 2
    je read_memory
    cmp di, 3
    je invoke
    cmp di, 5
    je invoke
    cmp di, 6
    je invoke
    cmp di, 7
    je invoke
    cmp di, 8
    je invoke
    cmp di, 9
    je invoke
    cmp di, 10
    je invoke
    cmp di, 11
    je store_pool_pointer
    cmp di, 4
    jne failed
    mov es:[si], cx
    mov word ptr es:[si+2], ds
    jmp next
store_pool_pointer:
    ; DS is the original data segment. ES is the relocated army segment
    ; loaded from its DGROUP word by flag 0x100.
    mov [si], cx
    mov [si+2], es
    jmp next
write_memory:
    mov ds, ax
    mov dx, si
    xor bx, bx
    mov ah, 0x3f
    int 0x21
    jc failed
    cmp ax, cx
    jne failed
    jmp next
read_memory:
    mov ds, ax
    mov dx, si
send:
    mov bx, 1
    mov ah, 0x40
    int 0x21
    jc failed
    cmp ax, cx
    jne failed
    jmp next
invoke:
    mov word ptr cs:[target], si
    mov word ptr cs:[target+2], es
    mov word ptr cs:[saved_sp], sp
    test cx, cx
    jz enter
    cmp cx, 32
    ja failed
    push cs
    pop ds
    xor bx, bx
    mov dx, args
    mov ah, 0x3f
    int 0x21
    cmp ax, cx
    jne failed
    mov si, cx
    ; For far pointers into the army pool the argument's segment comes from
    ; a relocated word in DGROUP. The final input word gives its byte index.
    cmp word ptr cs:[cmd], 7
    jb check_dgroup_arg
    cmp word ptr cs:[cmd], 9
    jae push_argument
    sub si, 2
    mov di, [si+args]
    mov bx, [di+args]
    mov es, word ptr cs:[game_ds]
    mov ax, es:[bx]
    mov [di+args], ax
    jmp push_argument
check_dgroup_arg:
    cmp word ptr cs:[cmd], 5
    jne push_argument
    mov ax, word ptr cs:[game_ds]
    mov word ptr [si+args-2], ax
push_argument:
    sub si, 2
    push word ptr [si+args]
    test si, si
    jnz push_argument
enter:
    mov ds, word ptr cs:[game_ds]
    push cs
    mov bx, returned
    push bx
    push word ptr cs:[target+2]
    push word ptr cs:[target]
    .byte 0xcb
returned:
    mov sp, word ptr cs:[saved_sp]
    cmp word ptr cs:[cmd], 10
    je next
    mov word ptr cs:[result], ax
    mov word ptr cs:[return_seg], dx
    push cs
    pop ds
    mov dx, result
    mov cx, 2
    cmp word ptr [cmd], 8
    jb check_pointer
    mov ax, [return_seg]
    mov [result+2], ax
    mov cx, 4
    jmp send
check_pointer:
    cmp word ptr [cmd], 6
    jne send
    ; AX=offset and DX=segment on return from a far-pointer function.
    mov si, word ptr [return_seg]
    xor ax, ax
    or si, si
    jz wrote_pointer
    inc ax
wrote_pointer:
    mov word ptr [result+2], ax
    mov cx, 4
    jmp send
finished:
    mov ax, 0x4c00
    int 0x21
failed:
    mov ax, 0x4c01
    int 0x21
game_ds: .word 0
saved_sp: .word 0
target: .long 0
result: .long 0
return_seg: .word 0
cmd: .zero 8
args: .zero 32
