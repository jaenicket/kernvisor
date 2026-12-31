# Kleines Testsystem für VMs: wechselt in den 64-Bit-Modus und ruft main auf
.section .mb,"a"
.align 8
m: .long 0xE85250D6,0,e-m,-(0xE85250D6+0+(e-m)); .word 0,0; .long 8
e:
.text
.code32
.globl _start
_start: cli; mov $stack,%esp
 mov $pd,%edi; mov $0x83,%eax; mov $2048,%ecx
1: mov %eax,(%edi); movl $0,4(%edi); add $0x200000,%eax; add $8,%edi; loop 1b
 mov $pdpt,%edi; mov $pd+3,%eax; mov $4,%ecx
1: mov %eax,(%edi); add $4096,%eax; add $8,%edi; loop 1b
 movl $pdpt+3,pml4; mov $pml4,%eax; mov %eax,%cr3; mov %cr4,%eax; or $0x620,%eax; mov %eax,%cr4
 mov $0xC0000080,%ecx; rdmsr; or $0x100,%eax; wrmsr; mov %cr0,%eax; or $0x80000001,%eax; and $~4,%eax; mov %eax,%cr0
 lgdt gp; ljmp $8,$l
.code64
l: mov $16,%ax; mov %ax,%ds; mov %ax,%es; mov %ax,%ss; mov $stack,%rsp; call main
1: hlt; jmp 1b
.altmacro
.macro st n
 .align 16
 push $\n
 jmp common
.endm
.globl stubs
.align 16
stubs:
.set i,0
.rept 256
 st %i
 .set i,i+1
.endr
common: push %rax;push %rcx;push %rdx;push %rsi;push %rdi;push %r8;push %r9;push %r10;push %r11
 mov 72(%rsp),%rdi; lea 80(%rsp),%rsi; cld; call irq
 pop %r11;pop %r10;pop %r9;pop %r8;pop %rdi;pop %rsi;pop %rdx;pop %rcx;pop %rax; add $8,%rsp; iretq
# Start weiterer Prozessoren: wird nach 0x8000 kopiert
.code16
.globl ap,ape,aprun
ap: cli; xor %ax,%ax; mov %ax,%ds; lgdtl 0x8000+agp-ap; mov $0x11,%eax; mov %eax,%cr0; ljmpl $8,$ap32
agp: .word 23; .long agdt
ape:
.code32
ap32: mov $16,%ax; mov %ax,%ds; mov %ax,%es; mov %ax,%ss; mov %cr4,%eax; or $0x620,%eax; mov %eax,%cr4
 mov $pml4,%eax; mov %eax,%cr3; mov $0xC0000080,%ecx; rdmsr; or $0x100,%eax; wrmsr; mov $0x80010033,%eax; mov %eax,%cr0
 lgdt gp; ljmp $8,$ap64
.code64
ap64: mov $16,%ax; mov %ax,%ds; mov %ax,%es; mov %ax,%ss; mov 0xFEE00020,%eax; shr $24,%eax; mov %eax,%edi
 inc %eax; shl $13,%eax; lea aps(%rax),%rsp; call apmain
1: hlt; jmp 1b
.data
.align 8
agdt: .quad 0,0x00CF9A000000FFFF,0x00CF92000000FFFF
gdt: .quad 0,0x00AF9B000000FFFF,0x00CF93000000FFFF
gp: .word 23; .quad gdt
.bss
.align 16
aps: .skip 8*8192
.align 4096
pml4: .skip 4096
pdpt: .skip 4096
pd: .skip 16384
 .skip 16384
stack:
