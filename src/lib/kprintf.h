/* kprintf.h - tiny printf for the serial console */
#ifndef KPRINTF_H
#define KPRINTF_H

/* Supports %d %u %x %s %c %% and an optional width, e.g. %5d or %-10s */
void kprintf(const char* fmt, ...);

#endif
