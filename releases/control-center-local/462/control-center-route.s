/* Extra route evaluated after the existing application table. All four saved
   registers have live values at the original call site. */
.text
.global cc_route
cc_route:
    cmpq $0, -0xb8(%rbp)
    jne .Lresume
    cmpq $52, -0xa0(%rbp)
    jne .Lresume
    push %rcx
    push %rsi
    push %rdi
    mov -0xc8(%rbp), %rsi
    lea bundle_path(%rip), %rdi
    mov $52, %ecx
    repe cmpsb
    pop %rdi
    pop %rsi
    pop %rcx
    jne .Lresume
    lea app_name(%rip), %rax
    mov %rax, -0xb8(%rbp)
.Lresume:
    mov $1, %eax
    jmp resume_run_script
bundle_path:
    .ascii "/system_ex/rnps/apps/NPXS40003/application.ps.bundle"
app_name:
    .asciz "cc"
