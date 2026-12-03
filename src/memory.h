/* memory.h - Memory manager: per-process stacks + a shared heap */
#ifndef MEMORY_H
#define MEMORY_H

#include "types.h"
#include "config.h"

void  memory_init(void);

/* Stacks: fixed 8 KB slots, one per process */
void* stack_alloc(void);            /* returns the LOWEST address of a free slot, or NULL */
void  stack_free(void* base);       /* give the slot back                               */

/* Heap: variable-size blocks, best-fit, owned by the calling process */
void* kmalloc(uint32_t size);       /* NULL if there is no space */
void  kfree(void* ptr);
void  kfree_all(int pid);           /* free every block owned by pid (on termination) */

/* Information for the shell */
void  memory_print(void);
uint32_t heap_free_bytes(void);

#endif
