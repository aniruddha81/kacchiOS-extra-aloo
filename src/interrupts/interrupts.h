/* interrupts.h - turn interrupts off and back on safely */
#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include "types.h"

/* Turn interrupts OFF and return the old EFLAGS value.
   Use it like this:
       uint32_t flags = irq_disable();
       ... touch the process table or the heap ...
       irq_restore(flags);                                        */
static inline uint32_t irq_disable(void) {
    uint32_t flags;
    __asm__ volatile ("pushfl\n\tpopl %0\n\tcli" : "=r"(flags) : : "memory");
    return flags;
}

/* Turn interrupts back ON only if they were on before irq_disable(). */
static inline void irq_restore(uint32_t flags) {
    if (flags & 0x200) {                 /* bit 9 of EFLAGS = IF */
        __asm__ volatile ("sti" : : : "memory");
    }
}

static inline void irq_enable(void) {
    __asm__ volatile ("sti" : : : "memory");
}

#endif
