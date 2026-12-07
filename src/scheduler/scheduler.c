/* scheduler.c - preemptive priority scheduling, round robin on ties, aging */
#include "scheduler.h"
#include "process.h"
#include "interrupts.h"
#include "config.h"

static volatile uint32_t ticks = 0;
static int time_quantum = DEFAULT_QUANTUM;
static int quantum_left = DEFAULT_QUANTUM;
static int aging_on     = 1;

/* ===== Context switch (Member 3) ===== */

/* Every new process starts here */
static void process_start(void) {
    proc_table[current_pid].entry();
    process_exit();
}

/* Fake stack, as if the process had called context_switch() */
uint32_t context_init_stack(uint8_t* stack_top) {
    uint32_t* sp = (uint32_t*)stack_top;
    *(--sp) = 0;
    *(--sp) = (uint32_t)process_start;
    *(--sp) = 0;      /* ebp */
    *(--sp) = 0;      /* ebx */
    *(--sp) = 0;      /* esi */
    *(--sp) = 0;      /* edi */
    *(--sp) = 0x202;  /* EFLAGS, IF = 1 */
    return (uint32_t)sp;
}

/* Interrupts must be off */
void resched(void) {
    int old_pid = current_pid;
    int next    = pick_next();
    pcb_t* old_p  = &proc_table[old_pid];
    pcb_t* next_p = &proc_table[next];

    quantum_left = time_quantum;
    next_p->eff_priority = next_p->priority;

    if (next == old_pid) return;

    if (old_p->state == PR_CURRENT)
        process_set_state(old_pid, PR_READY);
    process_set_state(next, PR_CURRENT);
    current_pid = next;

    context_switch(&old_p->esp, next_p->esp);
}

void yield(void) {
    uint32_t flags = irq_disable();
    resched();
    irq_restore(flags);
}

/* ===== Policy (Member 5) ===== */

void scheduler_init(void) {
    ticks        = 0;
    time_quantum = DEFAULT_QUANTUM;
    quantum_left = DEFAULT_QUANTUM;
    aging_on     = 1;
}

/* Highest eff_priority wins; scanning from current+1 gives round robin */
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
    if (best == -1) best = 0;
    return best;
}

/* Timer interrupt, every tick */
void scheduler_tick(void) {
    int i;
    ticks++;
    proc_table[current_pid].cpu_ticks++;

    for (i = 0; i < MAX_PROCS; i++)
        if (proc_table[i].state == PR_SLEEPING && ticks >= proc_table[i].wake_tick)
            process_set_state(i, PR_READY);

    if (aging_on && ticks % AGING_INTERVAL == 0)
        for (i = 0; i < MAX_PROCS; i++)
            if (proc_table[i].state == PR_READY && proc_table[i].eff_priority < MAX_EFF_PRIORITY)
                proc_table[i].eff_priority++;

    quantum_left--;
    if (quantum_left <= 0)
        resched();
}

void sleep(uint32_t n) {
    uint32_t flags = irq_disable();
    if (current_pid != 0 && n > 0) {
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
