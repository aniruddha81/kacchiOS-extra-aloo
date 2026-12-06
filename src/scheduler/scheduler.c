/* scheduler.c - Scheduler
 *
 * POLICY: preemptive priority scheduling.
 *   - The READY process with the highest eff_priority runs.
 *   - Equal priority: round robin (search starts after the current process).
 *   - A process runs for at most time_quantum ticks, then the scheduler runs again.
 *   - AGING: every AGING_INTERVAL ticks each READY process gets eff_priority + 1,
 *     so a low-priority process cannot wait forever. When a process is picked,
 *     its eff_priority goes back to its base priority.
 */
#include "scheduler.h"
#include "process.h"
#include "interrupts.h"
#include "config.h"

static volatile uint32_t ticks = 0;          /* timer ticks since boot          */
static int time_quantum = DEFAULT_QUANTUM;   /* configurable (shell: quantum N) */
static int quantum_left = DEFAULT_QUANTUM;   /* ticks left for the current proc */
static int aging_on     = 1;

/* ===================== Context switch (Member 3) ===================== */

/* Every new process starts here (context_switch 'returns' into it). */
static void process_start(void) {
    /* interrupts are already ON: context_switch popped EFLAGS = 0x202 */
    proc_table[current_pid].entry();   /* run the process's code       */
    process_exit();                    /* it returned: terminate it    */
}

/* Build a stack that looks as if the process had called context_switch().
   When context_switch() switches to it, it pops these values and 'ret'
   jumps to process_start().

        stack_top -> | 0              |  fake return address of process_start
                     | process_start  |  popped by 'ret'
                     | 0              |  ebp
                     | 0              |  ebx
                     | 0              |  esi
                     | 0              |  edi
         new esp  -> | 0x202          |  EFLAGS (IF = 1: interrupts on)       */
uint32_t context_init_stack(uint8_t* stack_top) {
    uint32_t* sp = (uint32_t*)stack_top;
    *(--sp) = 0;
    *(--sp) = (uint32_t)process_start;
    *(--sp) = 0;      /* ebp */
    *(--sp) = 0;      /* ebx */
    *(--sp) = 0;      /* esi */
    *(--sp) = 0;      /* edi */
    *(--sp) = 0x202;  /* EFLAGS */
    return (uint32_t)sp;
}

/* Choose the next process and switch to it. Interrupts MUST be off. */
void resched(void) {
    int old_pid = current_pid;
    int next    = pick_next();
    pcb_t* old_p  = &proc_table[old_pid];
    pcb_t* next_p = &proc_table[next];

    quantum_left = time_quantum;               /* fresh time slice            */
    next_p->eff_priority = next_p->priority;   /* aging: reset when picked    */

    if (next == old_pid) return;               /* same process keeps running  */

    if (old_p->state == PR_CURRENT)            /* preempted or yielded,       */
        process_set_state(old_pid, PR_READY);  /* (not sleeping/blocked/dead) */
    process_set_state(next, PR_CURRENT);
    current_pid = next;

    context_switch(&old_p->esp, next_p->esp);
    /* We get here only when the scheduler picks old_pid again later. */
}

void yield(void) {
    uint32_t flags = irq_disable();
    resched();
    irq_restore(flags);
}

/* ===================== Policy (Member 5) ===================== */

void scheduler_init(void) {
    ticks        = 0;
    time_quantum = DEFAULT_QUANTUM;
    quantum_left = DEFAULT_QUANTUM;
    aging_on     = 1;
}

/* Highest eff_priority wins. We look at pids in the order
   current+1, current+2, ..., current, so among equal priorities the one
   right after the current process wins: that is round robin.
   The current process (CURRENT) competes too; it is checked last.        */
int pick_next(void) {
    int best = -1, i;
    for (i = 1; i <= MAX_PROCS; i++) {
        int pid = (current_pid + i) % MAX_PROCS;
        proc_state_t s = proc_table[pid].state;
        if (s == PR_READY || (pid == current_pid && s == PR_CURRENT)) {
            if (best == -1 || proc_table[pid].eff_priority > proc_table[best].eff_priority)
                best = pid;
        }
    }
    if (best == -1) best = 0;   /* cannot happen: pid 0 is always READY or CURRENT */
    return best;
}

/* Runs inside the timer interrupt, 100 times a second, interrupts off. */
void scheduler_tick(void) {
    int i;
    ticks++;
    proc_table[current_pid].cpu_ticks++;

    /* 1. wake up sleepers whose time has come */
    for (i = 0; i < MAX_PROCS; i++)
        if (proc_table[i].state == PR_SLEEPING && ticks >= proc_table[i].wake_tick)
            process_set_state(i, PR_READY);

    /* 2. aging: waiting processes slowly gain priority */
    if (aging_on && ticks % AGING_INTERVAL == 0)
        for (i = 0; i < MAX_PROCS; i++)
            if (proc_table[i].state == PR_READY && proc_table[i].eff_priority < MAX_EFF_PRIORITY)
                proc_table[i].eff_priority++;

    /* 3. time quantum used up? then pick again */
    quantum_left--;
    if (quantum_left <= 0)
        resched();
}

void sleep(uint32_t n) {
    uint32_t flags = irq_disable();
    if (current_pid != 0 && n > 0) {         /* the null process must never sleep */
        proc_table[current_pid].wake_tick = ticks + n;
        process_set_state(current_pid, PR_SLEEPING);
        resched();
    }
    irq_restore(flags);
}

uint32_t get_ticks(void)          { return ticks; }
int      get_time_quantum(void)   { return time_quantum; }
void     set_aging(int on)        { aging_on = on; }
int      get_aging(void)          { return aging_on; }

void set_time_quantum(int n) {
    if (n < 1) n = 1;
    time_quantum = n;
}
