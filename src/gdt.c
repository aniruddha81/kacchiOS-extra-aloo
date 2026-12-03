/* gdt.c - flat GDT: one code segment and one data segment covering all 4 GB */
#include "gdt.h"
#include "types.h"

struct gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_mid;
    uint8_t  access;        /* present, ring 0, code or data */
    uint8_t  granularity;   /* 4 KB pages, 32-bit, top 4 bits of limit */
    uint8_t  base_high;
} __attribute__((packed));

struct gdt_ptr {
    uint16_t limit;         /* size of the table - 1 */
    uint32_t base;          /* address of the table  */
} __attribute__((packed));

static struct gdt_entry gdt[3];
static struct gdt_ptr   gdt_pointer;

extern void gdt_flush(uint32_t gdt_ptr_address);   /* in interrupts.S */

static void gdt_set(int i, uint32_t base, uint32_t limit, uint8_t access, uint8_t gran) {
    gdt[i].limit_low   = limit & 0xFFFF;
    gdt[i].base_low    = base & 0xFFFF;
    gdt[i].base_mid    = (base >> 16) & 0xFF;
    gdt[i].access      = access;
    gdt[i].granularity = ((limit >> 16) & 0x0F) | (gran & 0xF0);
    gdt[i].base_high   = (base >> 24) & 0xFF;
}

void gdt_init(void) {
    gdt_set(0, 0, 0,       0,    0);      /* entry 0 must be empty    */
    gdt_set(1, 0, 0xFFFFF, 0x9A, 0xCF);   /* 0x08: kernel code, 0-4GB */
    gdt_set(2, 0, 0xFFFFF, 0x92, 0xCF);   /* 0x10: kernel data, 0-4GB */

    gdt_pointer.limit = sizeof(gdt) - 1;
    gdt_pointer.base  = (uint32_t)&gdt;
    gdt_flush((uint32_t)&gdt_pointer);
}
