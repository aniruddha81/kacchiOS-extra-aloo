/* kprintf.c - tiny printf for the serial console */
#include "kprintf.h"
#include "serial.h"
#include "string.h"
#include "interrupts.h"

/* We have no C library, so use the compiler's built-in varargs */
typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, type)   __builtin_va_arg(ap, type)
#define va_end(ap)         __builtin_va_end(ap)

/* Print s padded with spaces to 'width' characters */
static void put_padded(const char* s, int width, int left_align) {
    int len = (int)strlen(s);
    if (!left_align) while (len < width) { serial_putc(' '); width--; }
    serial_puts(s);
    if (left_align)  while (len < width) { serial_putc(' '); width--; }
}

/* Turn a number into text in base 10 or 16 */
static void num_to_str(uint32_t value, int base, char* out) {
    char tmp[12];
    int i = 0, j = 0;
    if (value == 0) tmp[i++] = '0';
    while (value > 0) {
        tmp[i++] = "0123456789abcdef"[value % base];
        value /= base;
    }
    while (i > 0) out[j++] = tmp[--i];   /* digits came out backwards */
    out[j] = '\0';
}

void kprintf(const char* fmt, ...) {
    va_list args;
    char buf[13];
    /* Interrupts off: one kprintf line is never cut in half by another process */
    uint32_t flags = irq_disable();

    va_start(args, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') { serial_putc(*fmt); continue; }
        fmt++;                                    /* skip '%' */

        int left_align = 0, width = 0;
        if (*fmt == '-') { left_align = 1; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt - '0'); fmt++; }

        switch (*fmt) {
        case 'd': {
            int v = va_arg(args, int);
            if (v < 0) { buf[0] = '-'; num_to_str(0u - (uint32_t)v, 10, buf + 1); }
            else       { num_to_str((uint32_t)v, 10, buf); }
            put_padded(buf, width, left_align);
            break;
        }
        case 'u': num_to_str(va_arg(args, uint32_t), 10, buf); put_padded(buf, width, left_align); break;
        case 'x': num_to_str(va_arg(args, uint32_t), 16, buf); put_padded(buf, width, left_align); break;
        case 's': { const char* s = va_arg(args, const char*); put_padded(s ? s : "(null)", width, left_align); break; }
        case 'c': serial_putc((char)va_arg(args, int)); break;
        case '%': serial_putc('%'); break;
        case '\0': fmt--; break;                  /* format ended with '%' */
        default:  serial_putc('%'); serial_putc(*fmt); break;
        }
    }
    va_end(args);

    irq_restore(flags);
}
