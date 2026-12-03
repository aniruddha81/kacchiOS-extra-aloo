/* interrupts.S - assembly entry points for GDT, IDT, timer and exceptions */
.section .text

/* void gdt_flush(uint32_t gdt_ptr_address) */
.global gdt_flush
gdt_flush:
    movl 4(%esp), %eax
    lgdt (%eax)               /* load our GDT                       */
    movw $0x10, %ax           /* 0x10 = kernel data segment         */
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    ljmp $0x08, $1f           /* far jump reloads CS = 0x08 (code)  */
1:  ret

/* void idt_load(uint32_t idt_ptr_address) */
.global idt_load
idt_load:
    movl 4(%esp), %eax
    lidt (%eax)
    ret

/* Timer interrupt (IRQ0 -> vector 32). The CPU has already pushed
   EFLAGS, CS and EIP and turned interrupts off.                      */
.global irq0_stub
irq0_stub:
    pusha                     /* save eax, ecx, edx, ebx, esp, ebp, esi, edi */
    cld                       /* C code expects the direction flag clear     */
    call timer_handler        /* may switch to another process and come back later */
    popa                      /* restore the registers                       */
    iret                      /* restore EIP, CS, EFLAGS: back to the process */

/* Any other IRQ (all masked, so only spurious ones): ignore it */
.global irq_ignore_stub
irq_ignore_stub:
    iret

/* CPU exceptions 0-31: push the number and call exception_handler(number) */
.macro EXCEPTION num
exception_\num:
    cli
    pushl $\num
    call exception_handler    /* prints a panic message, never returns */
2:  hlt
    jmp 2b
.endm

.irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
EXCEPTION \n
.endr

.section .rodata
.global exception_stub_table
exception_stub_table:
.irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
.long exception_\n
.endr
