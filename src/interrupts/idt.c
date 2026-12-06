/* idt.c - IDT setup, PIC setup, CPU exception handler */
#include "idt.h"
#include "gdt.h"
#include "io.h"
#include "kprintf.h"
#include "process.h"

struct idt_entry {
    uint16_t offset_low;    /* handler address, low 16 bits  */
    uint16_t selector;      /* code segment: 0x08            */
    uint8_t  zero;
    uint8_t  type_attr;     /* 0x8E = present, ring 0, 32-bit interrupt gate */
    uint16_t offset_high;   /* handler address, high 16 bits */
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

static struct idt_entry idt[256];
static struct idt_ptr   idt_pointer;

/* defined in interrupts.S */
extern void idt_load(uint32_t idt_ptr_address);
extern void irq0_stub(void);
extern void irq_ignore_stub(void);
extern uint32_t exception_stub_table[32];

static void idt_set_gate(int n, uint32_t handler) {
    idt[n].offset_low  = handler & 0xFFFF;
    idt[n].selector    = KERNEL_CODE_SEG;
    idt[n].zero        = 0;
    idt[n].type_attr   = 0x8E;
    idt[n].offset_high = (handler >> 16) & 0xFFFF;
}

void idt_init(void) {
    int i;
    for (i = 0; i < 32; i++)                     /* 0-31: CPU exceptions   */
        idt_set_gate(i, exception_stub_table[i]);
    idt_set_gate(32, (uint32_t)irq0_stub);       /* 32: timer (IRQ0)       */
    for (i = 33; i < 48; i++)                    /* 33-47: other IRQs, unused */
        idt_set_gate(i, (uint32_t)irq_ignore_stub);

    idt_pointer.limit = sizeof(idt) - 1;
    idt_pointer.base  = (uint32_t)&idt;
    idt_load((uint32_t)&idt_pointer);
}

/* The PIC starts with IRQ0-7 on vectors 8-15, which clash with CPU
   exceptions. We move IRQ0-7 to 32-39 and IRQ8-15 to 40-47.          */
void pic_init(void) {
    outb(0x20, 0x11);  outb(0xA0, 0x11);   /* ICW1: start setup          */
    outb(0x21, 0x20);  outb(0xA1, 0x28);   /* ICW2: first vector 32 / 40 */
    outb(0x21, 0x04);  outb(0xA1, 0x02);   /* ICW3: slave is on IRQ2     */
    outb(0x21, 0x01);  outb(0xA1, 0x01);   /* ICW4: 8086 mode            */
    outb(0x21, 0xFE);  outb(0xA1, 0xFF);   /* mask all except IRQ0 timer */
}

static const char* exception_names[32] = {
    "Divide by zero", "Debug", "NMI", "Breakpoint", "Overflow",
    "Bound range", "Invalid opcode", "Device not available",
    "Double fault", "Coprocessor overrun", "Invalid TSS",
    "Segment not present", "Stack fault", "General protection fault",
    "Page fault", "Reserved", "FPU error", "Alignment check",
    "Machine check", "SIMD error", "Virtualization", "Control protection",
    "Reserved", "Reserved", "Reserved", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Security", "Reserved"
};

/* A bug in our kernel: print what happened and stop the machine */
void exception_handler(uint32_t number) {
    kprintf("\n*** KERNEL PANIC: exception %u (%s) in pid %d ***\n",
            number, number < 32 ? exception_names[number] : "?", getpid());
    for (;;) __asm__ volatile ("cli; hlt");
}
