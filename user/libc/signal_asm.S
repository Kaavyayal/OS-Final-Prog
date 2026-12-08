    .text
    .global sa_restorer
sa_restorer:
    mov $15, %rax
    syscall
    ud2     #can't be reached