/* ipc.c - message passing
 *
 * Every PCB has a mailbox that holds ONE message (has_msg, msg, msg_from).
 *   send():    put the message in the receiver's mailbox; if the receiver is
 *              BLOCKED waiting for it, make it READY. Never waits.
 *   receive(): if the mailbox is empty, become BLOCKED and let others run;
 *              when woken up, take the message out.
 */
#include "ipc.h"
#include "process.h"
#include "scheduler.h"
#include "interrupts.h"
#include "kprintf.h"

int send(int to_pid, int msg) {
    uint32_t flags = irq_disable();
    pcb_t* p;

    /* pid 0 runs the shell and never calls receive(): a message sent to it
       would sit in its mailbox forever and every later send would fail. */
    if (to_pid == 0 || !process_exists(to_pid)) { irq_restore(flags); return -1; }
    p = &proc_table[to_pid];
    if (p->has_msg)              { irq_restore(flags); return -1; }   /* mailbox full */

    p->msg      = msg;
    p->msg_from = current_pid;
    p->has_msg  = 1;
    if (p->state == PR_BLOCKED)                      /* it was waiting for this */
        process_set_state(to_pid, PR_READY);

    irq_restore(flags);
    return 0;
}

int receive(int* from_pid) {
    uint32_t flags = irq_disable();
    pcb_t* me = &proc_table[current_pid];
    int msg;

    if (current_pid == 0 && !me->has_msg) {          /* the null process must never block */
        irq_restore(flags);
        kprintf("receive: the null process cannot wait\n");
        return 0;
    }
    while (!me->has_msg) {                           /* nothing yet: wait */
        process_set_state(current_pid, PR_BLOCKED);
        resched();                                   /* returns after send() woke us */
    }
    msg = me->msg;
    if (from_pid) *from_pid = me->msg_from;
    me->has_msg = 0;

    irq_restore(flags);
    return msg;
}
