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

void timer_handler(void) {
    outb(0x20, 0x20);    /* EOI to the PIC FIRST: we may switch away inside
                            scheduler_tick() and not return here for a while */
    scheduler_tick();
}
