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

/* ---------- creation ---------- */

int process_create(const char* name, void (*entry)(void), int priority) {
    uint32_t flags = irq_disable();
    int pid = -1, i;
    uint8_t* stack;
    pcb_t* p;

    process_reap();                                  /* free stacks of dead processes first */

    for (i = 1; i < MAX_PROCS; i++) {                /* slot 0 is the null process */
        if (proc_table[i].state == PR_FREE || proc_table[i].state == PR_TERMINATED) {
            pid = i;
            break;
        }
    }
    if (pid == -1) { irq_restore(flags); return -1; }        /* table full */

    stack = stack_alloc();
    if (stack == NULL) { irq_restore(flags); return -1; }    /* no stack slot */

    if (priority < MIN_PRIORITY) priority = MIN_PRIORITY;
    if (priority > MAX_PRIORITY) priority = MAX_PRIORITY;

    p = &proc_table[pid];
    memset(p, 0, sizeof(pcb_t));                     /* state becomes PR_FREE */
    p->pid          = pid;
    strncpy(p->name, name, PROC_NAME_LEN);
    p->priority     = priority;
    p->eff_priority = priority;
    p->stack_base   = stack;
    p->entry        = entry;
    p->esp          = context_init_stack(stack + STACK_SIZE);  /* fake saved context */

    process_set_state(pid, PR_READY);                /* FREE -> READY */
    irq_restore(flags);
    return pid;
}

/* ---------- termination ---------- */

int process_kill(int pid) {
    uint32_t flags;
    pcb_t* p;

    if (pid <= 0 || pid >= MAX_PROCS) return -1;     /* pid 0 can never be killed */
    flags = irq_disable();
    p = &proc_table[pid];
    if (p->state == PR_FREE || p->state == PR_TERMINATED) {
        irq_restore(flags);
        return -1;
    }

    kfree_all(pid);                                  /* 1. give back its heap blocks */
    process_set_state(pid, PR_TERMINATED);           /* 2. mark it dead              */

    if (pid == current_pid) {
        /* We are running on this process's stack, so we cannot free it now.
           process_reap() frees it later. resched() never returns here,
           because the scheduler never picks a TERMINATED process.            */
        resched();
    }

    stack_free(p->stack_base);                       /* 3. not running: free its stack now */
    p->stack_base = NULL;
    irq_restore(flags);
    return 0;
}

void process_exit(void) {
    process_kill(current_pid);                       /* never returns */
}

/* Free the stack of every TERMINATED process that still owns one.
   Safe because the caller is running, so it is not TERMINATED itself. */
void process_reap(void) {
    uint32_t flags = irq_disable();
    int i;
    for (i = 1; i < MAX_PROCS; i++) {
        if (proc_table[i].state == PR_TERMINATED && proc_table[i].stack_base != NULL
            && i != current_pid) {
            stack_free(proc_table[i].stack_base);
            proc_table[i].stack_base = NULL;
        }
    }
    irq_restore(flags);
}

/* ---------- utility functions ---------- */

int getpid(void) { return current_pid; }

int process_exists(int pid) {
    return pid >= 0 && pid < MAX_PROCS &&
           proc_table[pid].state != PR_FREE && proc_table[pid].state != PR_TERMINATED;
}

proc_state_t process_get_state(int pid) {
    if (pid < 0 || pid >= MAX_PROCS) return PR_FREE;
    return proc_table[pid].state;
}

int process_get_priority(int pid) {
    return process_exists(pid) ? proc_table[pid].priority : -1;
}

int process_set_priority(int pid, int priority) {
    if (pid == 0 || !process_exists(pid)) return -1;
    if (priority < MIN_PRIORITY || priority > MAX_PRIORITY) return -1;
    proc_table[pid].priority     = priority;
    proc_table[pid].eff_priority = priority;
    return 0;
}

const char* process_get_name(int pid) {
    if (pid < 0 || pid >= MAX_PROCS || proc_table[pid].state == PR_FREE) return "";
    return proc_table[pid].name;
}

int process_count(void) {
    int i, n = 0;
    for (i = 0; i < MAX_PROCS; i++)
        if (process_exists(i)) n++;
    return n;
}

void process_print_table(void) {
    int i;
    uint32_t flags = irq_disable();
    kprintf("%-4s %-12s %-11s %-5s %-5s %-8s %s\n",
            "PID", "NAME", "STATE", "PRIO", "EFF", "CPU", "STACK");
    for (i = 0; i < MAX_PROCS; i++) {
        pcb_t* p = &proc_table[i];
        if (p->state == PR_FREE) continue;
        kprintf("%-4d %-12s %-11s %-5d %-5d %-8u 0x%x\n",
                p->pid, p->name, state_name(p->state), p->priority,
                p->eff_priority, p->cpu_ticks, (uint32_t)p->stack_base);
    }
    irq_restore(flags);
}
