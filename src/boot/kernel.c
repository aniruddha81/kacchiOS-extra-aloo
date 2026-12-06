/* kernel.c - boots the system, then becomes the null process (pid 0) */
#include "types.h"
#include "config.h"
#include "serial.h"
#include "kprintf.h"
#include "interrupts.h"
#include "gdt.h"
#include "idt.h"
#include "timer.h"
#include "memory.h"
#include "process.h"
#include "scheduler.h"
#include "shell.h"

void kmain(void) {
    serial_init();
    kprintf("\n========================================\n");
    kprintf("    kacchiOS - Minimal Baremetal OS\n");
    kprintf("========================================\n");

    gdt_init();         kprintf("[ok] GDT\n");
    idt_init();         kprintf("[ok] IDT\n");
    pic_init();         kprintf("[ok] PIC\n");
    memory_init();      kprintf("[ok] memory manager\n");
    process_init();     kprintf("[ok] process table (pid 0 = null process)\n");
    scheduler_init();   kprintf("[ok] scheduler, quantum %d ticks\n", DEFAULT_QUANTUM);
    timer_init(TIMER_HZ); kprintf("[ok] timer %d Hz\n", TIMER_HZ);

    /* Last step on purpose: no timer interrupt may fire before all subsystems are ready. */
    irq_enable();       /* from now on the timer can preempt us */

    shell_run();        /* the null process: never returns */
}
