/* timer.c - Programmable Interval Timer (PIT), channel 0 */
#include "timer.h"
#include "io.h"
#include "scheduler.h"

#define PIT_BASE_FREQ 1193182   /* the PIT's crystal runs at 1.193182 MHz */

void timer_init(uint32_t hz) {
    uint32_t divisor = PIT_BASE_FREQ / hz;   /* 100 Hz -> 11931 */
    outb(0x43, 0x36);                        /* channel 0, lo+hi byte, mode 3 (square wave) */
    outb(0x40, divisor & 0xFF);              /* low byte  */
    outb(0x40, (divisor >> 8) & 0xFF);       /* high byte */
}
/*
 * timer_handler - called from irq0_stub on every PIT tick (100 Hz).
 *
 * The End-Of-Interrupt (EOI) is sent to the PIC before scheduler_tick().
 * scheduler_tick() can call resched() and switch to another process, and
 * this call may not return for a long time. The PIC keeps IRQ0 marked
 * "in service" until it receives an EOI, so sending it late would stop
 * all further timer ticks and therefore all preemption.
 */
void timer_handler(void) {
    outb(0x20, 0x20);    /* EOI to the PIC FIRST: we may switch away inside
                            scheduler_tick() and not return here for a while */
    scheduler_tick();
}
