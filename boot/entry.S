.section .multiboot
.align 8
header_start:
.long 0xe85250d6
.long 0
.long header_end-header_start
.long -(0xe85250d6 + (header_end-header_start))
/* Request an 800x600x32 linear framebuffer. */
.short 5
.short 1
.long 20
.long 800
.long 600
.long 32
.align 8
.short 0
.short 0
.long 8
header_end:

.section .bss
.align 16
stack_bottom:
.skip 16384
stack_top:

.section .text
.global _start
.type _start,@function
.extern kmain
_start:
    cli
    mov $stack_top, %esp
    push %ebx
    push %eax
    call kmain
.hang:
    hlt
    jmp .hang
