/* ipc.h - Inter-process communication: one-message mailbox per process */
#ifndef IPC_H
#define IPC_H

int send(int to_pid, int msg);   /* 0 ok, -1 if no such process or its mailbox is full */
int receive(int* from_pid);      /* waits (BLOCKED) until a message arrives, returns it */

#endif
