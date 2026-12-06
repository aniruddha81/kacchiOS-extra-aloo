/* demo.h - demo processes for the shell's 'run' command */
#ifndef DEMO_H
#define DEMO_H

typedef struct {
    const char* name;
    void      (*entry)(void);
    const char* about;
} demo_t;

extern const demo_t demos[];
extern const int    demo_count;
extern int          consumer_pid;    /* used by the IPC demo */

#endif
