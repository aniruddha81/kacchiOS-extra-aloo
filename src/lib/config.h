/* config.h - every tunable number of kacchiOS in one place */
#ifndef CONFIG_H
#define CONFIG_H

/* Processes */
#define MAX_PROCS        16          /* size of the process table          */
#define PROC_NAME_LEN    16          /* max length of a process name       */
#define MIN_PRIORITY     1           /* lowest priority a user process gets */
#define MAX_PRIORITY     10          /* highest priority                   */
#define NULL_PRIORITY    0           /* the null process (pid 0) only      */
#define MAX_EFF_PRIORITY 50          /* aging never raises priority above  */

/* Memory */
#define STACK_SIZE       8192        /* 8 KB stack per process             */
#define HEAP_SIZE        (1024*1024) /* 1 MB heap shared by all processes  */

/* Timer and scheduler */
#define TIMER_HZ         100         /* timer interrupts per second (10 ms) */
#define DEFAULT_QUANTUM  5           /* ticks a process runs before switch  */
#define AGING_INTERVAL   10          /* every 10 ticks, waiting procs +1    */

#endif
