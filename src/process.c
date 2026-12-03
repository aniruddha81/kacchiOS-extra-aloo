/* process.c - Process manager */
#include "process.h"
#include "memory.h"
#include "scheduler.h"
#include "string.h"
#include "interrupts.h"
#include "kprintf.h"

pcb_t proc_table[MAX_PROCS];
int   current_pid = 0;
static int trace_on = 0;

void process_init(void) {
    memset(proc_table, 0, sizeof(proc_table));      /* every slot PR_FREE */
    /* kmain itself becomes pid 0, the null process. It already has a stack
       (the 16 KB boot stack) and is already running.                      */
    proc_table[0].pid          = 0;
    strncpy(proc_table[0].name, "null", PROC_NAME_LEN);
    proc_table[0].state        = PR_CURRENT;
    proc_table[0].priority     = NULL_PRIORITY;
    proc_table[0].eff_priority = NULL_PRIORITY;
    proc_table[0].stack_base   = NULL;
    current_pid = 0;
}

