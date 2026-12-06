/* idt.h - Interrupt Descriptor Table and PIC */
#ifndef IDT_H
#define IDT_H

#include "types.h"

void idt_init(void);   /* fill the IDT and load it                 */
void pic_init(void);   /* move IRQs to vectors 32-47, unmask timer */
void exception_handler(uint32_t number);   /* called from interrupts.S */

#endif
