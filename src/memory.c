/* memory.c - Memory manager
 *
 * Memory map (addresses grow downwards in this picture):
 *
 *   1 MB           kernel code, data, bss (includes pid 0's 16 KB boot stack)
 *   __kernel_end   STACK AREA: MAX_PROCS slots x STACK_SIZE bytes
 *                  HEAP AREA:  HEAP_SIZE bytes, managed as a list of blocks
 */
#include "memory.h"
#include "process.h"
#include "interrupts.h"
#include "kprintf.h"

extern uint8_t __kernel_end[];          /* set by link.ld: first free byte after the kernel */

/* ---------- stacks ---------- */
static uint8_t* stack_area;              /* start of the stack slots */
static int      stack_used[MAX_PROCS];   /* 1 = slot in use, 0 = free */

/* ---------- heap ---------- */
typedef struct block {
    uint32_t      size;     /* bytes the user can use (header not included) */
    int           free;     /* 1 = free, 0 = allocated                      */
    int           owner;    /* pid that allocated it, -1 if free            */
    struct block* next;     /* next block in memory, NULL = last block      */
} block_t;                  /* 16 bytes                                     */

#define HEADER_SIZE  sizeof(block_t)
#define MIN_SPLIT    16     /* only split if the leftover piece holds at least 16 bytes */

static uint8_t* heap_area;
static block_t* heap_head;              /* first block */

void memory_init(void) {
    int i;
    stack_area = __kernel_end;                          /* already 4 KB aligned */
    for (i = 0; i < MAX_PROCS; i++) stack_used[i] = 0;

    heap_area = stack_area + MAX_PROCS * STACK_SIZE;
    heap_head = (block_t*)heap_area;                    /* one big free block */
    heap_head->size  = HEAP_SIZE - HEADER_SIZE;
    heap_head->free  = 1;
    heap_head->owner = -1;
    heap_head->next  = NULL;
}

/* ===== Stack allocation ===== */

void* stack_alloc(void) {
    uint32_t flags = irq_disable();
    int i;
    for (i = 0; i < MAX_PROCS; i++) {
        if (!stack_used[i]) {
            stack_used[i] = 1;
            irq_restore(flags);
            return stack_area + i * STACK_SIZE;
        }
    }
    irq_restore(flags);
    return NULL;                                        /* all slots taken */
}

void stack_free(void* base) {
    int i;
    if (base == NULL) return;
    i = ((uint8_t*)base - stack_area) / STACK_SIZE;
    if (i < 0 || i >= MAX_PROCS) return;                /* not one of ours */
    stack_used[i] = 0;
}

/* ===== Heap allocation ===== */

static uint32_t align8(uint32_t n) {
    return (n + 7) & ~7u;                               /* round up to a multiple of 8 */
}

void* kmalloc(uint32_t size) {
    block_t *b, *best = NULL;
    uint32_t flags;

    if (size == 0) return NULL;
    size = align8(size);
    flags = irq_disable();

    /* BEST FIT: the smallest free block that is big enough */
    for (b = heap_head; b != NULL; b = b->next) {
        if (b->free && b->size >= size && (best == NULL || b->size < best->size))
            best = b;
    }
    if (best == NULL) {                                 /* out of memory */
        irq_restore(flags);
        return NULL;
    }

    /* SPLIT: if the block is much bigger, cut off the rest as a new free block */
    if (best->size >= size + HEADER_SIZE + MIN_SPLIT) {
        block_t* rest = (block_t*)((uint8_t*)best + HEADER_SIZE + size);
        rest->size  = best->size - size - HEADER_SIZE;
        rest->free  = 1;
        rest->owner = -1;
        rest->next  = best->next;
        best->size  = size;
        best->next  = rest;
    }

    best->free  = 0;
    best->owner = getpid();
    irq_restore(flags);
    return (uint8_t*)best + HEADER_SIZE;                /* user memory starts after the header */
}

/* MERGE: join every pair of neighbouring free blocks into one */
static void merge_free_blocks(void) {
    block_t* b = heap_head;
    while (b != NULL && b->next != NULL) {
        if (b->free && b->next->free) {
            b->size += HEADER_SIZE + b->next->size;     /* swallow the next block */
            b->next  = b->next->next;                   /* stay on b: maybe merge again */
        } else {
            b = b->next;
        }
    }
}

void kfree(void* ptr) {
    block_t *b, *target;
    uint32_t flags;

    if (ptr == NULL) return;
    target = (block_t*)((uint8_t*)ptr - HEADER_SIZE);
    flags = irq_disable();

    for (b = heap_head; b != NULL; b = b->next)         /* is it really one of our blocks? */
        if (b == target) break;
    if (b == NULL || b->free) {
        kprintf("kfree: invalid or double free of 0x%x\n", (uint32_t)ptr);
        irq_restore(flags);
        return;
    }

    b->free  = 1;
    b->owner = -1;
    merge_free_blocks();
    irq_restore(flags);
}

void kfree_all(int pid) {
    block_t* b;
    uint32_t flags = irq_disable();
    for (b = heap_head; b != NULL; b = b->next) {
        if (!b->free && b->owner == pid) {
            b->free  = 1;
            b->owner = -1;
        }
    }
    merge_free_blocks();
    irq_restore(flags);
}

uint32_t heap_free_bytes(void) {
    block_t* b;
    uint32_t total = 0;
    uint32_t flags = irq_disable();
    for (b = heap_head; b != NULL; b = b->next)
        if (b->free) total += b->size;
    irq_restore(flags);
    return total;
}

void memory_print(void) {
    block_t* b;
    int i, used = 0;
    uint32_t flags = irq_disable();

    for (i = 0; i < MAX_PROCS; i++) used += stack_used[i];
    kprintf("Stack area: 0x%x, %d slots of %d bytes, %d in use\n",
            (uint32_t)stack_area, MAX_PROCS, STACK_SIZE, used);
    kprintf("Heap area:  0x%x, %u bytes, %u free\n",
            (uint32_t)heap_area, (uint32_t)HEAP_SIZE, heap_free_bytes());
    kprintf("  %-12s %-10s %-6s %s\n", "address", "size", "state", "owner");
    for (b = heap_head; b != NULL; b = b->next) {
        if (b->free) kprintf("  0x%-10x %-10u %-6s -\n", (uint32_t)b + HEADER_SIZE, b->size, "free");
        else         kprintf("  0x%-10x %-10u %-6s pid %d\n", (uint32_t)b + HEADER_SIZE, b->size, "used", b->owner);
    }
    irq_restore(flags);
}
