/* shell.c - the null process (pid 0) runs this shell. It never sleeps,
   blocks or exits, so the scheduler always has something to run. */
#include "shell.h"
#include "serial.h"
#include "string.h"
#include "kprintf.h"
#include "process.h"
#include "scheduler.h"
#include "memory.h"
#include "ipc.h"
#include "demo.h"

#define MAX_INPUT 128

/* Read one line. While no key is pressed, give the CPU to others. */
static void read_line(char* buf) {
    int pos = 0;
    while (1) {
        char c;
        if (!serial_has_char()) {
            process_reap();      /* housekeeping: free stacks of dead processes */
            yield();             /* nothing typed: let other processes run */
            continue;
        }
        c = serial_getc();
        if (c == '\r' || c == '\n') {
            buf[pos] = '\0';
            serial_puts("\n");
            return;
        } else if ((c == '\b' || c == 0x7F) && pos > 0) {
            pos--;
            serial_puts("\b \b");
        } else if (c >= 32 && c < 127 && pos < MAX_INPUT - 1) {
            buf[pos++] = c;
            serial_putc(c);
        }
    }
}

/* Split "run hog 7" into words: argv = {"run","hog","7"}, returns 3 */
static int split(char* line, char* argv[], int max) {
    int argc = 0;
    while (*line && argc < max) {
        while (*line == ' ') *line++ = '\0';
        if (*line == '\0') break;
        argv[argc++] = line;
        while (*line && *line != ' ') line++;
    }
    return argc;
}

/* "42" or "-7" -> 1 and *out set; "abc", "4x", "" -> 0 (atoi would give 0 or 4).
   At most 9 digits: longer numbers overflow int and atoi would wrap them
   (e.g. "kill 4294967297" would become "kill 1"). */
static int parse_int(const char* s, int* out) {
    const char* p = s;
    int digits = 0;
    if (*p == '-') p++;
    if (*p == '\0') return 0;
    for (; *p; p++, digits++)
        if (*p < '0' || *p > '9' || digits >= 9) return 0;
    *out = atoi(s);
    return 1;
}

/* "on" -> 1, "off" -> 0, anything else -> -1 */
static int parse_on_off(const char* s) {
    if (strcmp(s, "on") == 0)  return 1;
    if (strcmp(s, "off") == 0) return 0;
    return -1;
}

static void cmd_help(void) {
    int i;
    kprintf("Commands:\n");
    kprintf("  ps                    process table\n");
    kprintf("  mem                   memory map and heap blocks\n");
    kprintf("  run <demo> [prio]     start a demo process (prio 1-10, default 5)\n");
    kprintf("  kill <pid>            terminate a process\n");
    kprintf("  prio <pid> <n>        change priority\n");
    kprintf("  send <pid> <n>        send message n to a process\n");
    kprintf("  quantum [n]           show or set the time quantum (ticks)\n");
    kprintf("  aging on|off          turn aging on or off\n");
    kprintf("  trace on|off          print every state transition\n");
    kprintf("  memtest               heap allocate/free/merge test\n");
    kprintf("  ipcdemo               start consumer + producer\n");
    kprintf("  uptime                ticks since boot\n");
    kprintf("Demos:\n");
    for (i = 0; i < demo_count; i++)
        kprintf("  %-10s %s\n", demos[i].name, demos[i].about);
}

static void cmd_run(int argc, char* argv[]) {
    int i, prio = 5, pid;
    if (argc < 2 || argc > 3) { kprintf("usage: run <demo> [prio]\n"); return; }
    if (argc == 3 && !parse_int(argv[2], &prio)) {
        kprintf("priority must be a number (1-10)\n");
        return;
    }
    for (i = 0; i < demo_count; i++) {
        if (strcmp(argv[1], demos[i].name) == 0) {
            pid = process_create(demos[i].name, demos[i].entry, prio);
            if (pid < 0) kprintf("could not create process (table or stacks full)\n");
            else         kprintf("created pid %d (%s), priority %d\n", pid, demos[i].name, process_get_priority(pid));
            if (pid >= 0 && strcmp(demos[i].name, "consumer") == 0) consumer_pid = pid;
            return;
        }
    }
    kprintf("no demo called '%s' (type help)\n", argv[1]);
}

static void cmd_memtest(void) {
    uint32_t before = heap_free_bytes();
    char *a, *b, *c, *d;
    kprintf("free heap before: %u bytes\n", before);
    a = kmalloc(64);  b = kmalloc(128);  c = kmalloc(64);
    kprintf("a=0x%x (64)  b=0x%x (128)  c=0x%x (64)\n", (uint32_t)a, (uint32_t)b, (uint32_t)c);
    kfree(b);
    kprintf("freed b; best fit should reuse b's hole for 100 bytes:\n");
    d = kmalloc(100);
    kprintf("d=0x%x (100) %s\n", (uint32_t)d, d == b ? "-> same address as b, best fit OK" : "");
    kfree(a); kfree(c); kfree(d);
    kfree(d);   /* double free: must be detected */
    kprintf("free heap after: %u bytes %s\n", heap_free_bytes(),
            heap_free_bytes() == before ? "-> all merged back, OK" : "-> LEAK!");
}

static void run_command(char* line) {
    char* argv[4];
    int argc = split(line, argv, 4);
    int a, b;
    process_reap();                  /* so 'ps' and 'mem' show freed stacks */
    if (argc == 0) return;

    if      (strcmp(argv[0], "help") == 0)  cmd_help();
    else if (strcmp(argv[0], "ps") == 0)    process_print_table();
    else if (strcmp(argv[0], "mem") == 0)   memory_print();
    else if (strcmp(argv[0], "run") == 0)   cmd_run(argc, argv);
    else if (strcmp(argv[0], "memtest") == 0) cmd_memtest();
    else if (strcmp(argv[0], "uptime") == 0)
        kprintf("%u ticks (%u seconds)\n", get_ticks(), get_ticks() / TIMER_HZ);
    else if (strcmp(argv[0], "kill") == 0) {
        if (argc != 2 || !parse_int(argv[1], &a)) kprintf("usage: kill <pid>\n");
        else if (process_kill(a) == 0)           kprintf("killed pid %d\n", a);
        else                                     kprintf("cannot kill pid %d\n", a);
    }
    else if (strcmp(argv[0], "prio") == 0) {
        if (argc != 3 || !parse_int(argv[1], &a) || !parse_int(argv[2], &b))
            kprintf("usage: prio <pid> <n>\n");
        else if (process_set_priority(a, b) == 0) kprintf("ok\n");
        else kprintf("cannot change priority (pid 1-15, prio 1-10)\n");
    }
    else if (strcmp(argv[0], "send") == 0) {
        if (argc != 3 || !parse_int(argv[1], &a) || !parse_int(argv[2], &b))
            kprintf("usage: send <pid> <n>\n");
        else if (a == 0)          kprintf("pid 0 is the shell; it does not receive messages\n");
        else if (send(a, b) == 0) kprintf("sent\n");
        else kprintf("send failed (no such process or mailbox full)\n");
    }
    else if (strcmp(argv[0], "quantum") == 0) {
        if (argc > 2 || (argc == 2 && !parse_int(argv[1], &a))) {
            kprintf("usage: quantum [n]\n");
            return;
        }
        if (argc == 2) set_time_quantum(a);
        kprintf("time quantum = %d ticks (%d ms)\n", get_time_quantum(), get_time_quantum() * 1000 / TIMER_HZ);
    }
    else if (strcmp(argv[0], "aging") == 0) {
        if (argc != 2 || (a = parse_on_off(argv[1])) < 0) { kprintf("usage: aging on|off\n"); return; }
        set_aging(a);
        kprintf("aging %s\n", get_aging() ? "on" : "off");
    }
    else if (strcmp(argv[0], "trace") == 0) {
        if (argc != 2 || (a = parse_on_off(argv[1])) < 0) { kprintf("usage: trace on|off\n"); return; }
        process_set_trace(a);
        kprintf("trace %s\n", a ? "on" : "off");
    }
    else if (strcmp(argv[0], "ipcdemo") == 0) {
        consumer_pid = process_create("consumer", demos[3].entry, 5);
        process_create("producer", demos[4].entry, 5);
        kprintf("started consumer (pid %d) and producer\n", consumer_pid);
    }
    else if (strcmp(argv[0], "crash") == 0) { volatile int z = 0; kprintf("%d\n", 100 / z); }
    else kprintf("unknown command '%s' (type help)\n", argv[0]);
}

void shell_run(void) {
    char line[MAX_INPUT];
    kprintf("Type 'help' for commands.\n");
    while (1) {
        kprintf("kacchiOS> ");
        read_line(line);
        run_command(line);
    }
}
