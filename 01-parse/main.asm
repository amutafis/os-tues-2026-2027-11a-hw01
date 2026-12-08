default rel

section .data
    number db "0099", 0
    buffer times 20 db 0

section .text
    global _start

; parse: превръща текста на адрес rsi (завършва с 0) в число в rbx
parse:
    xor rbx, rbx                ; rbx = 0 - тук натрупваме резултата
.loop:
    movzx rax, byte [rsi]       ; взимаме един символ в целия rax
    test al, al                 ; нулев байт ли е? (край на текста)
    jz .done
    sub rax, '0'                ; ASCII символ -> цифра ('7' -> 7)
    imul rbx, rbx, 10           ; rbx = rbx * 10  (12 -> 120)
    add rbx, rax                ; rbx = rbx + цифра (120 -> 123)
    inc rsi                     ; към следващия символ
    jmp .loop
.done:
    ret

; print: отпечатва числото от rbx в десетичен вид
print:
    mov rax, rbx                ; делимото е в rax
    lea rdi, [buffer + 19]      ; пишем буфера отзад напред
    mov byte [rdi], 10          ; последният байт е '\n'
    mov rcx, 10                 ; делител
.digit:
    xor rdx, rdx                ; div дели rdx:rax, затова нулираме rdx
    div rcx                     ; rax = частно, rdx = остатък (последна цифра)
    add dl, '0'                 ; цифра -> ASCII символ
    dec rdi
    mov [rdi], dl
    test rax, rax               ; има ли още цифри?
    jnz .digit

    ; write(1, rdi, buffer + 20 - rdi)
    lea rdx, [buffer + 20]
    sub rdx, rdi                ; дължина = цифрите + '\n'
    mov rsi, rdi                ; адрес на първата цифра
    mov rax, 1                  ; syscall write
    mov rdi, 1                  ; stdout
    syscall
    ret

_start:
    mov rsi, number
    call parse

    inc rbx                     ; добавяме 1 към числото

    call print

    mov rax, 60
    mov rdi, 0
    syscall
