# Multiboot2-Start, Wechsel in den 64-Bit-Modus, Interrupt- und VM-Eintritt
.section .mb2,"a"
.align 8
mb2: .long 0xE85250D6,0,mb2e-mb2,-(0xE85250D6+(mb2e-mb2))
.align 8
    .short 5,1; .long 20; .long 1280,800,32     # Framebuffer erwünscht, nicht Pflicht
.align 8
    .short 0,0; .long 8
mb2e:
.section .bss
.align 4096
.global pml4
pml4: .skip 4096
pdpt0: .skip 4096
pd0: .skip 16384
.global stack_top
stack: .skip 65536
stack_top:
.global ist_top
    .skip 16384
ist_top:
.section .gate,"aw"
.align 16
.global gdt_bytes
gdt_bytes: .quad 0,0x00AF9B000000FFFF,0x00CF93000000FFFF
gdt_tss: .fill 64,8,0            # ein TSS-Eintrag (16 Bytes) je Kern, siehe MAXCPU
.quad 0x00CFF3000000FFFF,0x00AFFB000000FFFF     # Ring 3: Daten 0x218, Code 0x220
.set gdt_len,.-gdt_bytes
.section .data
gdtr: .short gdt_len-1; .quad gdt_bytes
.global ap_stack
ap_stack: .quad 0
ap_gdt: .quad 0,0x00CF9A000000FFFF,0x00CF92000000FFFF
.section .text
.code32
.global _start
_start:
    cli
    cld
    mov $stack_top,%esp
    mov %eax,%ebp
    mov %ebx,%esi
    mov $0x80000001,%eax
    cpuid
    bt $29,%edx
    jnc 9f
    mov $pdpt0+3,%eax
    mov %eax,pml4
    mov $4,%ecx
    mov $pd0+3,%eax
    mov $pdpt0,%edi
1:  mov %eax,(%edi)
    add $4096,%eax
    add $8,%edi
    loop 1b
    mov $2048,%ecx
    mov $0x83,%eax
    mov $pd0,%edi
2:  mov %eax,(%edi)
    add $0x200000,%eax
    add $8,%edi
    loop 2b
    mov %cr4,%eax
    or $0x6A0,%eax              # PAE PGE OSFXSR OSXMMEXCPT
    mov %eax,%cr4
    mov $pml4,%eax
    mov %eax,%cr3
    mov $0xC0000080,%ecx
    rdmsr
    or $0x100,%eax
    wrmsr
    mov $0x80010033,%eax        # PG WP NE ET MP PE
    mov %eax,%cr0
    lgdt gdtr
    ljmp $8,$start64
9:  movl $0x4F364F36,0xB8000    # "66": keine 64-Bit-CPU
    hlt
    jmp 9b
.code64
start64:
    mov $16,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %ax,%ss
    xor %eax,%eax
    mov %ax,%fs
    mov %ax,%gs
    mov $stack_top,%rsp
    mov %ebp,%edi
    mov %esi,%esi
    call kmain
3:  hlt
    jmp 3b

# ---- Start der weiteren Kerne: ap_boot wird unter 1 MB kopiert und beginnt im Real Mode
.code16
.global ap_boot,ap_boot_end
ap_boot:
    cli
    cld
    mov %cs,%ax
    mov %ax,%ds
    lgdtl ap_gdtr-ap_boot
    mov $0x11,%eax
    mov %eax,%cr0
    ljmpl $8,$ap32
ap_gdtr: .short 23; .long ap_gdt
ap_boot_end:
.code32
ap32:
    mov $16,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %ax,%ss
    mov %cr4,%eax
    or $0x6A0,%eax
    mov %eax,%cr4
    mov $pml4,%eax
    mov %eax,%cr3
    mov $0xC0000080,%ecx
    rdmsr
    or $0x100,%eax
    wrmsr
    mov $0x80010033,%eax
    mov %eax,%cr0
    lgdt gdtr
    ljmp $8,$ap64
.code64
ap64:
    mov $16,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %ax,%ss
    xor %eax,%eax
    mov %ax,%fs
    mov %ax,%gs
    mov ap_stack,%rsp
    call ap_main
4:  hlt
    jmp 4b

# ---- Interrupts
.altmacro
.macro STUB n
stub\n:
    .if (\n==8)||(\n==10)||(\n==11)||(\n==12)||(\n==13)||(\n==14)||(\n==17)||(\n==21)||(\n==29)||(\n==30)
    .else
    push $0
    .endif
    push $\n
    jmp isr_common
.endm
.macro REF n
    .quad stub\n
.endm
.set i,0
.rept 256
    STUB %i
    .set i,i+1
.endr
isr_common:
    push %rax; push %rcx; push %rdx; push %rbx; push %rbp; push %rsi; push %rdi
    push %r8; push %r9; push %r10; push %r11; push %r12; push %r13; push %r14; push %r15
    mov %cr3,%rbx               # Aus dem Bereich des TPM kommend, gelten noch dessen Seitentabellen
    mov $pml4,%eax
    cmp %rax,%rbx
    je 1f
    mov %rax,%cr3
1:  mov %rsp,%rdi
    cld
    call isr
    mov $pml4,%eax
    cmp %rax,%rbx
    je isr_ret
    mov %rbx,%cr3
isr_ret:
    pop %r15; pop %r14; pop %r13; pop %r12; pop %r11; pop %r10; pop %r9; pop %r8
    pop %rdi; pop %rsi; pop %rbp; pop %rbx; pop %rdx; pop %rcx; pop %rax
    add $16,%rsp
    iretq

# void box_go(void **save, struct frame *f, u64 cr3): Eintritt in Ring 3. f liegt auf gate_stk
.global box_go
box_go:
    push %rbp; push %rbx; push %r12; push %r13; push %r14; push %r15
    mov %rsp,(%rdi)
    lgdt gdtr                   # Ein VM-Austritt setzt die Länge der GDT auf 64 KB. Dahinter soll Ring 3 nichts laden können
    mov %rsi,%rsp
    mov %rdx,%cr3
    jmp isr_ret
# void box_back(void *save): zurück zum Aufrufer von box_go
.global box_back
box_back:
    mov %rdi,%rsp
    push $2
    popfq
    mov $16,%eax
    mov %eax,%ds
    mov %eax,%es
    mov %eax,%ss
    xor %eax,%eax
    mov %eax,%fs
    mov %eax,%gs
    pop %r15; pop %r14; pop %r13; pop %r12; pop %rbx; pop %rbp
    ret
.section .rodata
.align 8
.global stubs
stubs:
.set i,0
.rept 256
    REF %i
    .set i,i+1
.endr
.section .text

.macro PUSHC
    push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15
.endm
.macro POPC
    pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx
.endm
.macro LOADG            # alles außer rax, rsp, rdi (Basis rdi)
    mov 8(%rdi),%rcx; mov 16(%rdi),%rdx; mov 24(%rdi),%rbx; mov 40(%rdi),%rbp; mov 48(%rdi),%rsi
    mov 64(%rdi),%r8; mov 72(%rdi),%r9; mov 80(%rdi),%r10; mov 88(%rdi),%r11
    mov 96(%rdi),%r12; mov 104(%rdi),%r13; mov 112(%rdi),%r14; mov 120(%rdi),%r15
.endm
.macro SAVEG
    mov %rcx,8(%rdi); mov %rdx,16(%rdi); mov %rbx,24(%rdi); mov %rbp,40(%rdi); mov %rsi,48(%rdi)
    mov %r8,64(%rdi); mov %r9,72(%rdi); mov %r10,80(%rdi); mov %r11,88(%rdi)
    mov %r12,96(%rdi); mov %r13,104(%rdi); mov %r14,112(%rdi); mov %r15,120(%rdi)
.endm

# int vmx_enter(u64 *regs, int launched)
.global vmx_enter
vmx_enter:
    PUSHC
    push %rdi
    mov $0x6C14,%eax
    vmwrite %rsp,%rax
    mov $0x6C16,%eax
    lea 1f(%rip),%rcx
    vmwrite %rcx,%rax
    test %esi,%esi
    LOADG
    mov 0(%rdi),%rax
    mov 56(%rdi),%rdi
    jnz 2f
    vmlaunch
    jmp 3f
2:  vmresume
3:  pop %rdi
    POPC
    mov $1,%eax
    ret
.align 16
1:  push %rdi
    mov 8(%rsp),%rdi
    mov %rax,0(%rdi)
    SAVEG
    pop %rax
    mov %rax,56(%rdi)
    pop %rdi
    POPC
    xor %eax,%eax
    ret

# void svm_enter(u64 *regs, u64 vmcb_pa, u64 host_pa)
.global svm_enter
svm_enter:
    PUSHC
    push %rdi
    push %rdx
    mov %rsi,%rax
    clgi
    sti
    vmload %rax
    LOADG
    mov 56(%rdi),%rdi
    vmrun %rax
    vmsave %rax
    push %rdi
    mov 16(%rsp),%rdi
    SAVEG
    pop %rax
    mov %rax,56(%rdi)
    pop %rax
    vmload %rax
    cli
    stgi
    pop %rdi
    POPC
    ret
.section .note.GNU-stack,"",@progbits
