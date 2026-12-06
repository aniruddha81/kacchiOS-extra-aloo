/* demo.c - demo processes. Each one shows one feature. */
#include "demo.h"
#include "process.h"
#include "scheduler.h"
#include "memory.h"
#include "ipc.h"
#include "kprintf.h"

int consumer_pid = -1;

/* Busy-wait until THIS process has used n more ticks of CPU time.
   cpu_ticks is volatile, so the compiler re-reads it every loop. */
static void use_cpu(uint32_t n) {
    uint32_t start = proc_table[getpid()].cpu_ticks;
    while (proc_table[getpid()].cpu_ticks - start < n) { }
}

/* Prints 5 times, sleeping 0.5 s between: round robin + SLEEPING + exit */
static void counter(void) {
    int i;
    for (i = 1; i <= 5; i++) {
        kprintf("  [%s pid %d] count %d\n", process_get_name(getpid()), getpid(), i);
        sleep(50);
    }
    kprintf("  [%s pid %d] done\n", process_get_name(getpid()), getpid());
}

/* Uses the CPU without sleeping: preemption, priority and aging */
static void hog(void) {
    int i;
    for (i = 1; i <= 5; i++) {
        use_cpu(100);                          /* 1 s of its own CPU time */
        kprintf("  [hog pid %d prio %d] step %d, cpu %u ticks\n",
                getpid(), process_get_priority(getpid()), i, proc_table[getpid()].cpu_ticks);
    }
}

/* Allocates heap memory and exits WITHOUT freeing two blocks:
   the memory manager must free them on termination */
static void memuser(void) {
    char* a = kmalloc(100);
    char* b = kmalloc(2000);
    char* c = kmalloc(300);
    kprintf("  [memuser pid %d] a=0x%x b=0x%x c=0x%x\n", getpid(), (uint32_t)a, (uint32_t)b, (uint32_t)c);
    kfree(b);
    kprintf("  [memuser pid %d] freed b, exiting with a and c still allocated\n", getpid());
    sleep(300);                                /* 3 s: time to type 'mem' and see a, c */
}

/* IPC: waits for messages, stops at 0 */
static void consumer(void) {
    int from, msg;
    while (1) {
        msg = receive(&from);
        kprintf("  [consumer pid %d] got %d from pid %d\n", getpid(), msg, from);
        if (msg == 0) break;
    }
}

/* IPC: sends 1..5 then 0 to the consumer */
static void producer(void) {
    int i;
    for (i = 1; i <= 5; i++) {
        while (send(consumer_pid, i) < 0) sleep(1);   /* mailbox full: try again */
        kprintf("  [producer pid %d] sent %d\n", getpid(), i);
        sleep(30);
    }
    while (send(consumer_pid, 0) < 0) sleep(1);
}

/* Runs until killed */
static void forever(void) {
    while (1) {
        kprintf("  [forever pid %d] still alive\n", getpid());
        sleep(200);
    }
}

const demo_t demos[] = {
    { "counter",  counter,  "prints 5 times with sleep (round robin)" },
    { "hog",      hog,      "CPU-bound, never sleeps (priority, aging)" },
    { "memuser",  memuser,  "allocates heap, exits without freeing" },
    { "consumer", consumer, "waits for IPC messages" },
    { "producer", producer, "sends messages to the consumer" },
    { "forever",  forever,  "never ends, use kill" },
};
const int demo_count = sizeof(demos) / sizeof(demos[0]);
