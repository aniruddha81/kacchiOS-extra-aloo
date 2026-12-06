/* serial.h - Serial port driver interface */
#ifndef SERIAL_H
#define SERIAL_H

#include "types.h"

void serial_init(void);
void serial_putc(char c);
void serial_puts(const char* str);
char serial_getc(void);
int  serial_has_char(void);   /* 1 if a key is waiting, 0 if not (never waits) */

#endif
