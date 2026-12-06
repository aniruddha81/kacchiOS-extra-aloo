/* timer.h - PIT timer */
#ifndef TIMER_H
#define TIMER_H

#include "types.h"

void timer_init(uint32_t hz);   /* make IRQ0 fire 'hz' times per second */
void timer_handler(void);       /* called from irq0_stub in interrupts.S */

#endif
