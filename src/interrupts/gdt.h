/* gdt.h - Global Descriptor Table */
#ifndef GDT_H
#define GDT_H

#define KERNEL_CODE_SEG 0x08   /* GDT entry 1 */
#define KERNEL_DATA_SEG 0x10   /* GDT entry 2 */

void gdt_init(void);

#endif
