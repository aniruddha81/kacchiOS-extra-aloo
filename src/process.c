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

/* ---------- state transitions ---------- */

const char* state_name(proc_state_t s) {
    switch (s) {
    case PR_FREE:       return "FREE";
    case PR_CURRENT:    return "CURRENT";
    case PR_READY:      return "READY";
    case PR_SLEEPING:   return "SLEEPING";
    case PR_BLOCKED:    return "BLOCKED";
    case PR_TERMINATED: return "TERMINATED";
    }
    return "?";
}

/* Which state changes are legal? Anything else is a bug. */
static int transition_ok(proc_state_t from, proc_state_t to) {
    switch (to) {
    case PR_READY:      return from == PR_FREE || from == PR_TERMINATED ||  /* created   */
                               from == PR_CURRENT ||                          /* preempted */
                               from == PR_SLEEPING || from == PR_BLOCKED;     /* woken up  */
    case PR_CURRENT:    return from == PR_READY;                              /* scheduled */
    case PR_SLEEPING:   return from == PR_CURRENT;                            /* sleep()   */
    case PR_BLOCKED:    return from == PR_CURRENT;                            /* receive() */
    case PR_TERMINATED: return from != PR_FREE && from != PR_TERMINATED;      /* exit/kill */
    case PR_FREE:       return 0;
    }
    return 0;
}

int process_set_state(int pid, proc_state_t new_state) {
    pcb_t* p = &proc_table[pid];
    if (!transition_ok(p->state, new_state)) {
        kprintf("[error] illegal transition pid %d: %s -> %s\n",
                pid, state_name(p->state), state_name(new_state));
        return -1;
    }
    if (trace_on)
        kprintf("[trace] pid %d (%s): %s -> %s\n",
                pid, p->name, state_name(p->state), state_name(new_state));
    p->state = new_state;
    return 0;
}

void process_set_trace(int on) { trace_on = on; }

