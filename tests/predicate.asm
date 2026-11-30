OPTION CASEMAP:NONE
.code
CheckPredicate PROC
    push rbx
    push rdi
    push rsi
    sub rsp, 20h
    mov rbx, rcx
    mov rdi, rcx
    mov rsi, rcx
    mov rax, 1122334455667788h
    call rdx
    setne r8b
    mov r10, rax
    mov rax, 1122334455667788h
    cmp r10, rax
    sete al
    shl al, 1
    or al, r8b
    movzx eax, al
    add rsp, 20h
    pop rsi
    pop rdi
    pop rbx
    ret
CheckPredicate ENDP
InvokeWalkingGateway PROC
    push rbx
    push rsi
    sub rsp, 38h
    mov [rsp+30h], r8
    mov rbx, rcx
    mov rsi, rcx
    mov rax, rdx
    mov r9d, [rcx+12ch]
    mov r8d, [rcx+124h]
    mov edx, [rcx+120h]
    mov byte ptr [rsp+20h], 0
    mov byte ptr [rsp+28h], 0
    mov r10d, 12345h
    mov r11d, 23456h
    call rax
    mov rcx, [rsp+30h]
    xor eax, eax
    cmp r10d, 12345h
    sete al
    xor edx, edx
    cmp r11d, 23456h
    sete dl
    and eax, edx
    mov [rcx], eax
    add rsp, 38h
    pop rsi
    pop rbx
    ret
InvokeWalkingGateway ENDP
END
