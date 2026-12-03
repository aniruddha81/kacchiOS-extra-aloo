/* scheduler.h - Scheduler and context switch */
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "types.h"

/* ---- context switch (Member 3) ---- */
void     context_switch(uint32_t* old_esp, uint32_t new_esp);   /* context_switch.S */
uint32_t context_init_stack(uint8_t* stack_top);  /* build a new process's first context */
void     resched(void);      /* pick the next process and switch to it. Interrupts must be OFF */
void     yield(void);        /* give the CPU away voluntarily */

/* ---- policy (Member 5) ---- */
void     scheduler_init(void);
void     scheduler_tick(void);           /* called by the timer 100 times a second */
int      pick_next(void);                /* which process should run next?        */
void     sleep(uint32_t ticks);          /* SLEEPING for this many ticks          */
uint32_t get_ticks(void);
void     set_time_quantum(int ticks);
int      get_time_quantum(void);
void     set_aging(int on);
int      get_aging(void);

#endif
