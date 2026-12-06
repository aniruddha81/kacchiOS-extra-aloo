/* process.h - Process manager */
#ifndef PROCESS_H
#define PROCESS_H

#include "types.h"
#include "config.h"

typedef enum {
    PR_FREE = 0,      /* table slot is empty                       */
    PR_CURRENT,       /* running on the CPU right now (exactly one) */
    PR_READY,         /* wants the CPU, waiting for its turn        */
    PR_SLEEPING,      /* waiting for a number of timer ticks (extra)*/
    PR_BLOCKED,       /* waiting for a message (extra)              */
    PR_TERMINATED     /* finished; heap freed, stack freed soon     */
} proc_state_t;

typedef struct {
    int          pid;
    char         name[PROC_NAME_LEN];
    proc_state_t state;
    int          priority;       /* base priority, 1 (low) .. 10 (high)       */
    int          eff_priority;   /* priority the scheduler uses (aging adds)  */
    uint32_t     esp;            /* saved stack pointer = the saved context   */
    uint8_t*     stack_base;     /* lowest address of its stack, NULL if none */
    void       (*entry)(void);   /* the function the process runs             */
    uint32_t     wake_tick;      /* SLEEPING: wake up when ticks reaches this */
    volatile uint32_t cpu_ticks; /* how many ticks it has run (statistics)  */
    int          has_msg;        /* IPC: 1 if a message is waiting            */
    int          msg;            /* IPC: the message                          */
    int          msg_from;       /* IPC: pid of the sender                    */
} pcb_t;

extern pcb_t proc_table[MAX_PROCS];
extern int   current_pid;

/* life cycle */
void process_init(void);                                   /* make kmain pid 0 */
int  process_create(const char* name, void (*entry)(void), int priority);
int  process_kill(int pid);                                /* 0 ok, -1 error */
void process_exit(void);                                   /* never returns  */
void process_reap(void);                                   /* free stacks of finished processes */

/* state changes go through here so we can check and trace them */
int  process_set_state(int pid, proc_state_t new_state);  /* 0 ok, -1 illegal */
void process_set_trace(int on);

/* utility functions */
int          getpid(void);
int          process_exists(int pid);
proc_state_t process_get_state(int pid);
int          process_get_priority(int pid);
int          process_set_priority(int pid, int priority);
const char*  process_get_name(int pid);
int          process_count(void);
const char*  state_name(proc_state_t s);
void         process_print_table(void);

#endif
