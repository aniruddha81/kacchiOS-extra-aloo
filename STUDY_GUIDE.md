# kacchiOS: The Complete Study Guide

How to read this guide:

- Read it **from top to bottom**. Each chapter only uses ideas from the chapters before it.
- Every code reference looks like [src/boot/kernel.c:30](src/boot/kernel.c#L30). Click it to jump to that line.
- 📍 marks the exact place in the code where a feature **starts**.
- ⭐ marks the **context switch**, which is Member 3's part (Aniruddha Roy).
- Real output in this guide was captured by running this kernel in QEMU. Memory addresses come from this build (`nm src/kernel.elf`). They move a little if the code size changes.
- To see the diagrams in VS Code, install the extension **"Markdown Preview Mermaid Support"** and open the preview (`Ctrl+Shift+V`). GitHub shows them without any extension.

---

## Contents

1. [The project in one page](#1-the-project-in-one-page)
2. [Build: from source files to a bootable kernel](#2-build-from-source-files-to-a-bootable-kernel)
3. [Architecture map](#3-architecture-map)
4. [Boot: from power on to the shell prompt](#4-boot-from-power-on-to-the-shell-prompt)
5. [Talking to the outside world: ports, serial, kprintf](#5-talking-to-the-outside-world-ports-serial-kprintf)
6. [GDT: the segment table](#6-gdt-the-segment-table)
7. [Interrupts: IDT, PIC, exceptions, critical sections](#7-interrupts-idt-pic-exceptions-critical-sections)
8. [Timer: the heartbeat of the scheduler](#8-timer-the-heartbeat-of-the-scheduler)
9. [Memory manager](#9-memory-manager)
10. [Process manager](#10-process-manager)
11. [Scheduler: the policy (who runs next)](#11-scheduler-the-policy-who-runs-next)
12. [⭐ Context switch (how we switch)](#12--context-switch-how-we-switch)
13. [IPC: message passing](#13-ipc-message-passing)
14. [Shell and demo processes](#14-shell-and-demo-processes)
15. [End-to-end traces](#15-end-to-end-traces)
16. [Safety: where and why interrupts are turned off](#16-safety-where-and-why-interrupts-are-turned-off)
17. [Design decisions and limitations](#17-design-decisions-and-limitations)
18. [Viva question bank](#18-viva-question-bank)
19. [Function index](#19-function-index)

---

## 1. The project in one page

### 1.1 What we were given

The original kacchiOS (git commit `41f8a2f`) could only do this:

1. boot in QEMU,
2. print a banner on the serial port,
3. read a line and print `You typed: ...`.

It had no interrupts, no processes, no memory management and no scheduler. Its whole `kmain` was one loop that called `serial_getc()`.

### 1.2 What we were asked to add

| Component | Task from the assignment PDF |
|---|---|
| Memory manager | Allocate memory for processes. Free it when a process terminates. |
| Process manager | States CURRENT, READY and TERMINATED. Creation, running, termination and state transitions. |
| Scheduler | It must perform the context switch. |

### 1.3 What we built

| Part | One-line summary | Main file |
|---|---|---|
| Interrupts | GDT, IDT, PIC remapping, a 100 Hz timer, and a panic message on CPU exceptions | [src/interrupts/idt.c](src/interrupts/idt.c), [src/interrupts/interrupts.S](src/interrupts/interrupts.S), [src/interrupts/timer.c](src/interrupts/timer.c), [src/interrupts/gdt.c](src/interrupts/gdt.c) |
| Memory manager | An 8 KB stack slot for each process, plus a 1 MB heap with best fit, splitting and merging. Memory is freed automatically on termination. | [src/memory/memory.c](src/memory/memory.c) |
| Process manager | A table of 16 PCBs. 6 states. Every state change is checked. Create, kill, exit, reap, and utility functions. | [src/process/process.c](src/process/process.c) |
| Scheduler | Preemptive priority scheduling, round robin for equal priorities, a configurable quantum, aging, and sleep | [src/scheduler/scheduler.c](src/scheduler/scheduler.c) |
| ⭐ Context switch | Assembly that saves one process's registers and loads another's | [src/scheduler/context_switch.S](src/scheduler/context_switch.S) |
| IPC | A one-message mailbox per process: `send()` and `receive()` | [src/process/ipc.c](src/process/ipc.c) |
| Shell | pid 0 runs a command shell with one command per feature | [src/shell/shell.c](src/shell/shell.c) |
| Demos | Small processes that each show one feature | [src/shell/demo.c](src/shell/demo.c) |

### 1.4 Checklist → code → how to show it

| Checklist item | Weight | Where it is in the code | Shell command that shows it |
|---|---|---|---|
| Stack allocation | Must | `stack_alloc` [src/memory/memory.c:49](src/memory/memory.c#L49) | `run counter`, then `ps` (STACK column) |
| Heap allocation | Must | `kmalloc` [src/memory/memory.c:77](src/memory/memory.c#L77) | `memtest`, `run memuser`, `mem` |
| Process table | Must | `proc_table` [src/process/process.c:9](src/process/process.c#L9), `pcb_t` [src/process/process.h:17](src/process/process.h#L17) | `ps` |
| Process creation | Must | `process_create` [src/process/process.c:73](src/process/process.c#L73) | `run counter` |
| State transition | Must | `process_set_state` [src/process/process.c:55](src/process/process.c#L55) | `trace on`, then `run counter` |
| Process termination | Must | `process_kill` [src/process/process.c:112](src/process/process.c#L112), `process_exit` [src/process/process.c:140](src/process/process.c#L140) | `kill <pid>` |
| Clear scheduling policy | Must | comment [src/scheduler/scheduler.c:1-10](src/scheduler/scheduler.c#L1-L10), `pick_next` [src/scheduler/scheduler.c:93](src/scheduler/scheduler.c#L93) | `run hog 3`, `run hog 8`, `ps` |
| Context switch | Must | [src/scheduler/context_switch.S:14](src/scheduler/context_switch.S#L14), `resched` [src/scheduler/scheduler.c:54](src/scheduler/scheduler.c#L54) | every switch |
| Stack deallocation | Good | `stack_free` [src/memory/memory.c:63](src/memory/memory.c#L63) | `kill <pid>`, then `mem` |
| Heap deallocation | Good | `kfree` [src/memory/memory.c:125](src/memory/memory.c#L125), `kfree_all` [src/memory/memory.c:147](src/memory/memory.c#L147) | `memtest`, `run memuser` |
| Utility functions | Good | [src/process/process.c:161-210](src/process/process.c#L161-L210) | `ps`, `prio` |
| Configurable time quantum | Good | `set_time_quantum` [src/scheduler/scheduler.c:145](src/scheduler/scheduler.c#L145) | `quantum 10` |
| Optimized memory allocation | Bonus | best fit [src/memory/memory.c:86-89](src/memory/memory.c#L86-L89), split [96-104](src/memory/memory.c#L96-L104), merge [113-123](src/memory/memory.c#L113-L123) | `memtest` |
| More states | Bonus | SLEEPING and BLOCKED, [src/process/process.h:12-13](src/process/process.h#L12-L13) | `ps` while `counter` or `consumer` runs |
| IPC | Bonus | `send` [src/process/ipc.c:10](src/process/ipc.c#L10), `receive` [src/process/ipc.c:40](src/process/ipc.c#L40) | `ipcdemo`, `send <pid> <n>` |
| Aging | Bonus | [src/scheduler/scheduler.c:119-122](src/scheduler/scheduler.c#L119-L122), reset at [src/scheduler/scheduler.c:61](src/scheduler/scheduler.c#L61) | `aging on` / `aging off` with `hog` |

### 1.5 Original files vs. files we wrote

| From the original kacchiOS | Changed by us | Written by us |
|---|---|---|
| `boot.S`, `link.ld`, `io.h`, `types.h` | `kernel.c` (rewritten), `serial.c` (added `serial_has_char`), `string.c` (added `strncpy`, `atoi`, `memcpy`, ...), `Makefile` (more objects and flags) | `config.h`, `memory.*`, `process.*`, `scheduler.*`, `context_switch.S`, `interrupts.*`, `gdt.*`, `idt.*`, `timer.*`, `ipc.*`, `kprintf.*`, `shell.*`, `demo.*` |

### 1.6 Who did which part (from [README.md](README.md))

| Member | Part | Files to own in the viva |
|---|---|---|
| 1 Lubna Sadia | Memory manager | `memory.c/h` |
| 2 Partho Protim Das | Process manager | `process.c/h` |
| **3 Aniruddha Roy** | **Context switch** | **`context_switch.S`, `scheduler.c` lines 21-78** |
| 4 Farzana Faiza Borno | Interrupts and timer | `gdt.c`, `idt.c`, `interrupts.S`, `timer.c` |
| 5 Hridika Mejabin Arobi | Scheduling policy and IPC | `scheduler.c` lines 80-148, `ipc.c` |
| 6 Ummey Rukaiya | Shell, demos, integration | `shell.c`, `demo.c`, `kernel.c` |

---

## 2. Build: from source files to a bootable kernel

### 2.1 The pipeline

```mermaid
flowchart LR
    C["*.c files"] -->|"gcc -m32 -ffreestanding ..."| O1["*.o"]
    S["*.S files<br/>boot.S, interrupts.S,<br/>context_switch.S"] -->|"as --32"| O2["*.o"]
    O1 --> LD["ld -m elf_i386 -T boot/link.ld"]
    O2 --> LD
    LD --> ELF["kernel.elf"]
    ELF -->|"qemu-system-i386 -kernel kernel.elf"| RUN["running OS<br/>talks over serial (stdio)"]
```

📍 Build starts at [src/Makefile:23](src/Makefile#L23) (`all: kernel.elf`). The link step is at [src/Makefile:25-26](src/Makefile#L25-L26).

### 2.2 Source folders

| Folder | Files | What they do together |
|---|---|---|
| `src/boot/` | `boot.S`, `link.ld`, `kernel.c` | start the machine and bring every part up |
| `src/memory/` | `memory.c/h` | memory manager |
| `src/process/` | `process.c/h`, `ipc.c/h` | process manager and message passing |
| `src/scheduler/` | `scheduler.c/h`, `context_switch.S` | scheduling policy and the context switch |
| `src/interrupts/` | `gdt`, `idt`, `interrupts.S/h`, `timer` | CPU tables, interrupts, timer |
| `src/lib/` | `config.h`, `types.h`, `io.h`, `serial`, `kprintf`, `string` | basic support used by everyone |
| `src/shell/` | `shell.c/h`, `demo.c/h` | the shell (pid 0) and demo processes |

Every folder is also an include path (`$(addprefix -I,$(DIRS))` in [src/Makefile:7-11](src/Makefile#L7-L11)), so a file can still write `#include "memory.h"` without a folder name.

### 2.3 Compiler flags ([src/Makefile:9-11](src/Makefile#L9-L11)) and why each one is needed

| Flag | Why |
|---|---|
| `-m32` | Build 32-bit x86 code. QEMU boots us in 32-bit protected mode. |
| `-ffreestanding` | There is no operating system under us, so the compiler must not assume a C library exists. |
| `-nostdinc`, `-fno-builtin` | Don't use system headers. Don't swap our `memset`/`strlen` for built-in versions. |
| `-fno-stack-protector` | The stack protector needs runtime support we don't have. |
| `-fno-pie -fno-pic` | Plain absolute addresses. The kernel always runs at 1 MB. |
| `-mgeneral-regs-only` | **The compiler never uses FPU/SSE registers.** So the context switch does not need to save them (see 12.3). |
| `-fno-tree-loop-distribute-patterns` | Stops GCC from turning the loop inside our own `memset` into a call to `memset` (endless recursion). |
| `-O2` | Optimize. Note that this can inline small functions. |

### 2.4 The linker script [src/boot/link.ld](src/boot/link.ld)

| Line | Meaning |
|---|---|
| [3](src/boot/link.ld#L3) `ENTRY(start)` | The first instruction to run is the label `start` in `boot.S`. |
| [6](src/boot/link.ld#L6) `. = 1M` | The kernel is placed at address 0x100000 (1 MB). Memory below 1 MB belongs to the BIOS and VGA. |
| [9](src/boot/link.ld#L9) `*(.multiboot)` | The Multiboot header goes first, so QEMU finds it in the first 8 KB. |
| [19](src/boot/link.ld#L19), [22](src/boot/link.ld#L22) | `__bss_start` / `__bss_end`: `boot.S` uses them to clear the BSS to zero. |
| [26-27](src/boot/link.ld#L26-L27) | `__kernel_end`, aligned to 4 KB: **the first free byte after the kernel**. The memory manager starts here. |

### 2.5 Commands

```bash
cd src
make            # build kernel.elf
make run        # run in QEMU, serial on your terminal (Ctrl+C quits)
make clean      # remove .o and kernel.elf
../run_demo.sh  # scripted demo of every feature (used for the video)
```

`make run` = `qemu-system-i386 -kernel kernel.elf -m 64M -serial stdio -display none -no-reboot` ([src/Makefile:34-35](src/Makefile#L34-L35)). `-no-reboot` makes QEMU stop instead of rebooting after a crash.

---

## 3. Architecture map

### 3.1 Layers

```mermaid
flowchart TB
    subgraph TOP["Processes"]
        SH["shell.c<br/>pid 0 (null process)"]
        DE["demo.c<br/>counter, hog, memuser,<br/>consumer, producer, forever"]
    end
    subgraph SVC["Kernel services"]
        IPC["ipc.c<br/>send / receive"]
        PM["process.c<br/>PCB table, create, kill"]
        SC["scheduler.c<br/>policy, resched, sleep"]
        CS["context_switch.S<br/>save / load registers"]
        MM["memory.c<br/>stacks + heap"]
    end
    subgraph INT["Interrupt layer"]
        TM["timer.c<br/>PIT, 100 Hz"]
        IS["interrupts.S<br/>irq0_stub, exception stubs"]
        IDT["idt.c<br/>IDT, PIC, panic"]
        GDT["gdt.c<br/>flat segments"]
    end
    subgraph BASE["Base support"]
        KP["kprintf.c"]
        SER["serial.c (COM1)"]
        STR["string.c"]
        IO["io.h inb / outb"]
    end
    BOOT["boot.S → kernel.c kmain"]

    SH --> PM & SC & MM & IPC
    DE --> SC & MM & IPC
    IPC --> SC
    PM --> MM & SC
    SC --> CS
    IS --> TM --> SC
    KP --> SER --> IO
    BOOT --> GDT & IDT & TM & MM & PM & SC & SH
```

### 3.2 The four entry points

| Entry | What triggers it | Code |
|---|---|---|
| Boot | QEMU jumps to `start` | [src/boot/boot.S:18](src/boot/boot.S#L18) |
| Timer tick | Hardware, every 10 ms | [src/interrupts/interrupts.S:28](src/interrupts/interrupts.S#L28) `irq0_stub` |
| CPU exception | A bug, e.g. divide by zero | [src/interrupts/interrupts.S:41-48](src/interrupts/interrupts.S#L41-L48) stubs → [src/interrupts/idt.c:73](src/interrupts/idt.c#L73) |
| New process | First `context_switch` into it | [src/scheduler/scheduler.c:24](src/scheduler/scheduler.c#L24) `process_start` |

---

## 4. Boot: from power on to the shell prompt

📍 **Feature starts:** [src/boot/boot.S:18](src/boot/boot.S#L18) `start:`

### 4.1 Step by step

1. QEMU reads `kernel.elf` and finds the **Multiboot header** at [src/boot/boot.S:2-6](src/boot/boot.S#L2-L6):
   - magic `0x1BADB002`,
   - flags `0`,
   - checksum = `-(magic + flags)`. The three values must add up to 0.
2. QEMU loads the kernel at 1 MB, switches the CPU to 32-bit protected mode, and jumps to `start`.
3. `start` ([src/boot/boot.S:18-29](src/boot/boot.S#L18-L29)):
   - `cli`: interrupts off. Nothing is set up yet.
   - `mov $stack_top, %esp`: use the 16 KB stack reserved at [src/boot/boot.S:9-12](src/boot/boot.S#L9-L12). **This boot stack later becomes pid 0's stack.**
   - `rep stosb` from `__bss_start` to `__bss_end`: sets all global variables to 0.
   - `call kmain`.
   - If `kmain` ever returned, the loop `cli; hlt; jmp` at [src/boot/boot.S:31-34](src/boot/boot.S#L31-L34) would stop the CPU. It never returns.
4. `kmain` ([src/boot/kernel.c:15-33](src/boot/kernel.c#L15-L33)) brings up each part **in order**:

| Line | Call | What it prepares | Chapter |
|---|---|---|---|
| [16](src/boot/kernel.c#L16) | `serial_init()` | COM1 port, so we can print | 5 |
| [21](src/boot/kernel.c#L21) | `gdt_init()` | flat code and data segments | 6 |
| [22](src/boot/kernel.c#L22) | `idt_init()` | interrupt table (exceptions + timer) | 7 |
| [23](src/boot/kernel.c#L23) | `pic_init()` | IRQs moved to vectors 32-47; only the timer unmasked | 7 |
| [24](src/boot/kernel.c#L24) | `memory_init()` | stack slots + one big free heap block | 9 |
| [25](src/boot/kernel.c#L25) | `process_init()` | empty table; **kmain becomes pid 0** | 10 |
| [26](src/boot/kernel.c#L26) | `scheduler_init()` | ticks = 0, quantum = 5, aging on | 11 |
| [27](src/boot/kernel.c#L27) | `timer_init(100)` | PIT fires 100 times a second | 8 |
| [30](src/boot/kernel.c#L30) | `irq_enable()` | `sti`: **interrupts on, preemption begins** | 7 |
| [32](src/boot/kernel.c#L32) | `shell_run()` | pid 0 runs the shell forever | 14 |

```mermaid
sequenceDiagram
    participant Q as QEMU
    participant B as boot.S start
    participant K as kmain
    participant HW as Hardware setup
    participant SH as shell_run (pid 0)
    Q->>B: load at 1 MB, jump to start
    B->>B: cli, esp = 16 KB boot stack, clear BSS
    B->>K: call kmain
    K->>HW: serial, GDT, IDT, PIC
    K->>HW: memory, process table, scheduler
    K->>HW: timer 100 Hz
    K->>K: irq_enable (sti) — LAST
    K->>SH: shell_run() never returns
    Note over SH: from now on the timer interrupts every 10 ms
```

### 4.2 Why is `irq_enable()` the very last step? ([src/boot/kernel.c:29-30](src/boot/kernel.c#L29-L30))

When interrupts come on, the timer can fire at once. The timer handler calls `scheduler_tick()`, which reads the process table and may call `resched()`. If the process table, the scheduler or the memory manager were not ready yet, that first tick would use garbage data. So everything is set up first, and `sti` comes last.

### 4.3 Boot output (real)

```
========================================
    kacchiOS - Minimal Baremetal OS
========================================
[ok] GDT
[ok] IDT
[ok] PIC
[ok] memory manager
[ok] process table (pid 0 = null process)
[ok] scheduler, quantum 5 ticks
[ok] timer 100 Hz
Type 'help' for commands.
kacchiOS>
```

---

## 5. Talking to the outside world: ports, serial, kprintf

### 5.1 I/O ports: [src/lib/io.h](src/lib/io.h)

x86 devices are controlled through **I/O ports**, using special instructions:

- `outb(port, value)` ([src/lib/io.h:7-9](src/lib/io.h#L7-L9)) writes one byte to a port.
- `inb(port)` ([src/lib/io.h:11-15](src/lib/io.h#L11-L15)) reads one byte.

The serial port, the PIC and the PIT are all programmed this way.

### 5.2 Serial port (COM1): [src/lib/serial.c](src/lib/serial.c)

There is no screen and no keyboard driver. All input and output goes through **COM1 at port 0x3F8** ([src/lib/serial.c:5](src/lib/serial.c#L5)). QEMU's `-serial stdio` connects it to your terminal.

```mermaid
flowchart LR
    KB["your keyboard"] --> TERM["terminal"] --> QEMU["QEMU -serial stdio"] --> COM1["COM1 port 0x3F8"] --> GETC["serial_getc()"] --> SHELL["shell"]
    SHELL --> PUTC["serial_putc()"] --> COM1
```

| Function | Line | What it does |
|---|---|---|
| `serial_init` | [25-33](src/lib/serial.c#L25-L33) | 38400 baud (divisor 3), 8 data bits, no parity, 1 stop bit, FIFO on |
| `serial_putc` | [39-45](src/lib/serial.c#L39-L45) | waits until port+5 bit 5 (transmitter empty) is set, then writes; turns `\n` into `\r\n` |
| `serial_getc` | [57-60](src/lib/serial.c#L57-L60) | **waits** until port+5 bit 0 (data ready) is set, then reads |
| `serial_has_char` | [62-64](src/lib/serial.c#L62-L64) | **added by us**: checks for a key **without waiting**. The shell needs this to `yield()` while you are not typing. |

The serial port is **polled**: we keep asking "is there data?". It is not interrupt driven.

### 5.3 kprintf: [src/lib/kprintf.c](src/lib/kprintf.c)

This is our own small `printf`. It supports `%d %u %x %s %c %%` and a width such as `%-10s` ([src/lib/kprintf.h:5](src/lib/kprintf.h#L5)).

- [src/lib/kprintf.c:8-11](src/lib/kprintf.c#L8-L11): there is no C library, so it uses the compiler's built-in `va_list`.
- [src/lib/kprintf.c:38](src/lib/kprintf.c#L38) and [68](src/lib/kprintf.c#L68): **it turns interrupts off for the whole call.** Without that, a timer tick could switch to another process in the middle of a line, and two processes' text would mix on one line.

### 5.4 string.c: [src/lib/string.c](src/lib/string.c)

`strlen`, `strcmp`, `strncpy`, `atoi`, `memset`, `memcpy`, ... We have no C library, so we wrote them. `memset` is used to clear PCBs ([src/process/process.c:14](src/process/process.c#L14), [96](src/process/process.c#L96)), and `strncpy` copies process names.

---

## 6. GDT: the segment table

📍 **Feature starts:** [src/interrupts/gdt.c:33](src/interrupts/gdt.c#L33) `gdt_init`

### 6.1 What and why

In 32-bit protected mode, **every memory access goes through a segment**. The CPU finds segments in the **GDT (Global Descriptor Table)**. We don't want segmentation, so we make it "flat": two segments that both start at address 0 and cover all 4 GB. A virtual address then equals the physical address.

The IDT (chapter 7) needs a valid code segment selector (0x08), so we must load our own GDT.

### 6.2 The three entries ([src/interrupts/gdt.c:34-36](src/interrupts/gdt.c#L34-L36))

| Index | Selector | Base | Limit | Access | Meaning |
|---|---|---|---|---|---|
| 0 | 0x00 | 0 | 0 | 0 | null descriptor (the CPU requires an empty entry 0) |
| 1 | **0x08** | 0 | 4 GB | `0x9A` = present, ring 0, code, readable | kernel code |
| 2 | **0x10** | 0 | 4 GB | `0x92` = present, ring 0, data, writable | kernel data |

- Granularity `0xCF` = 4 KB units (limit 0xFFFFF × 4 KB = 4 GB) and 32-bit mode.
- Selector = index × 8, so entry 1 → 0x08 and entry 2 → 0x10 ([src/interrupts/gdt.h:5-6](src/interrupts/gdt.h#L5-L6)).

### 6.3 Loading it: `gdt_flush` ([src/interrupts/interrupts.S:5-16](src/interrupts/interrupts.S#L5-L16))

1. `lgdt` tells the CPU where the table is.
2. Load 0x10 into `ds, es, fs, gs, ss`.
3. `ljmp $0x08, $1f`: **a far jump is the only way to reload CS**. You cannot `mov` into CS.

---

## 7. Interrupts: IDT, PIC, exceptions, critical sections

### 7.1 What is an interrupt?

An interrupt is a signal that makes the CPU stop what it is doing, run a handler, and then continue. There are two kinds:

- **Exceptions** come from the CPU itself (divide by zero, page fault, ...). Vectors 0-31.
- **Hardware IRQs** come from devices (timer, keyboard, ...). They pass through the PIC.

When an interrupt arrives and the source and target are both ring 0 (our case), the CPU:

1. pushes **EFLAGS, CS, EIP** onto the current stack,
2. for an interrupt gate, clears IF (interrupts off),
3. jumps to the handler address stored in the IDT.

`iret` undoes all three.

### 7.2 IDT: [src/interrupts/idt.c](src/interrupts/idt.c)

📍 **Feature starts:** [src/interrupts/idt.c:38](src/interrupts/idt.c#L38) `idt_init`

The IDT has 256 entries ([src/interrupts/idt.c:21](src/interrupts/idt.c#L21)). Each entry ([src/interrupts/idt.c:8-14](src/interrupts/idt.c#L8-L14)) holds the handler address, the code segment 0x08, and the type `0x8E` = present, ring 0, 32-bit **interrupt gate** (IF cleared on entry) ([src/interrupts/idt.c:30-36](src/interrupts/idt.c#L30-L36)).

```mermaid
flowchart LR
    subgraph IDT["IDT (256 entries)"]
        E["0 – 31<br/>CPU exceptions"]
        T["32<br/>timer IRQ0"]
        O["33 – 47<br/>other IRQs (masked)"]
        U["48 – 255<br/>unused"]
    end
    E --> ES["exception_N stubs<br/>interrupts.S:41-52"] --> EH["exception_handler(N)<br/>idt.c:73 — panic"]
    T --> IR["irq0_stub<br/>interrupts.S:28"] --> TH["timer_handler<br/>timer.c:23"]
    O --> IG["irq_ignore_stub<br/>interrupts.S:37 — just iret"]
```

Filling the table: [src/interrupts/idt.c:40-44](src/interrupts/idt.c#L40-L44). Loading it with `lidt`: [src/interrupts/interrupts.S:20-23](src/interrupts/interrupts.S#L20-L23).

### 7.3 PIC remapping: `pic_init` ([src/interrupts/idt.c:53-59](src/interrupts/idt.c#L53-L59))

📍 **Feature starts:** [src/interrupts/idt.c:53](src/interrupts/idt.c#L53)

**The problem:** at power on, the 8259 PIC sends IRQ0-7 on vectors 8-15. Those vectors are already used by CPU exceptions (8 = double fault, 13 = general protection fault, ...). The timer (IRQ0) would look like a double fault.

**The fix:** send the PIC four "initialization command words":

| Line | Command | Effect |
|---|---|---|
| [54](src/interrupts/idt.c#L54) | ICW1 `0x11` | start initialization on master (port 0x20) and slave (0xA0) |
| [55](src/interrupts/idt.c#L55) | ICW2 `0x20` / `0x28` | master IRQ0-7 → vectors 32-39; slave IRQ8-15 → 40-47 |
| [56](src/interrupts/idt.c#L56) | ICW3 `0x04` / `0x02` | the slave is connected to the master's IRQ2 |
| [57](src/interrupts/idt.c#L57) | ICW4 `0x01` | 8086 mode |
| [58](src/interrupts/idt.c#L58) | mask `0xFE` / `0xFF` | **block every IRQ except IRQ0 (the timer)** |

### 7.4 CPU exceptions: the panic handler

- [src/interrupts/interrupts.S:41-52](src/interrupts/interrupts.S#L41-L52): a macro builds 32 small stubs. Each one does `cli; push N; call exception_handler`.
- [src/interrupts/interrupts.S:54-59](src/interrupts/interrupts.S#L54-L59): a table of the 32 stub addresses, which `idt_init` reads.
- [src/interrupts/idt.c:73-77](src/interrupts/idt.c#L73-L77): `exception_handler(N)` prints `KERNEL PANIC: exception N (name) in pid P`, then halts forever with `cli; hlt`.

Show it with the shell command `crash` ([src/shell/shell.c:183](src/shell/shell.c#L183)). It divides by zero, which is exception 0.

### 7.5 Critical sections: `irq_disable` / `irq_restore` ([src/interrupts/interrupts.h](src/interrupts/interrupts.h))

**The problem:** the timer can interrupt the kernel at **any** instruction and switch to another process. If that happens halfway through changing the heap list or the process table, the other process sees broken data.

**The solution (single CPU):** turn interrupts off around code that touches shared data. With interrupts off, no timer tick can arrive, so no other process can run. This is the simplest form of **mutual exclusion**.

| Function | Line | What it does |
|---|---|---|
| `irq_disable()` | [12-16](src/interrupts/interrupts.h#L12-L16) | saves EFLAGS (`pushfl; popl`), then `cli`. Returns the old flags. |
| `irq_restore(flags)` | [19-23](src/interrupts/interrupts.h#L19-L23) | `sti` **only if** IF (bit 9 = 0x200) was set before |
| `irq_enable()` | [25-27](src/interrupts/interrupts.h#L25-L27) | plain `sti`. Used once, at boot. |

Why save and restore instead of a plain `cli` / `sti`? Because these calls **nest**. Example: `memory_print` disables interrupts and then calls `heap_free_bytes`, which also disables them. If `heap_free_bytes` ended with a plain `sti`, interrupts would come back on while `memory_print` was still in its critical section. With `irq_restore`, the inner call leaves them off.

Chapter 16 lists every place where this is used.

---

## 8. Timer: the heartbeat of the scheduler

📍 **Feature starts:** [src/interrupts/timer.c:8](src/interrupts/timer.c#L8) `timer_init`, and every tick enters at [src/interrupts/interrupts.S:28](src/interrupts/interrupts.S#L28) `irq0_stub`

### 8.1 Programming the PIT ([src/interrupts/timer.c:8-13](src/interrupts/timer.c#L8-L13))

The PIT (Programmable Interval Timer) has a crystal running at **1,193,182 Hz** ([src/interrupts/timer.c:6](src/interrupts/timer.c#L6)). It counts down from a divisor and raises IRQ0 each time the count reaches 0.

- divisor = 1193182 / 100 = **11931** → 100 interrupts per second → **1 tick = 10 ms**
- `outb(0x43, 0x36)`: channel 0, send the low byte then the high byte, mode 3 (square wave)
- the low and high bytes of the divisor go to port 0x40

`TIMER_HZ` is set in [src/lib/config.h:18](src/lib/config.h#L18).

### 8.2 The path of one tick

```mermaid
sequenceDiagram
    participant PIT
    participant PIC
    participant CPU
    participant S as irq0_stub
    participant T as timer_handler
    participant K as scheduler_tick
    participant R as resched
    PIT->>PIC: IRQ0 (every 10 ms)
    PIC->>CPU: vector 32
    CPU->>CPU: push EFLAGS, CS, EIP and clear IF
    CPU->>S: jump through IDT[32]
    S->>S: pusha (save all 8 registers), cld
    S->>T: call timer_handler
    T->>PIC: EOI = outb(0x20, 0x20) FIRST
    T->>K: scheduler_tick()
    K->>K: ticks++, cpu_ticks++, wake sleepers, aging
    alt quantum used up
        K->>R: resched() — may switch to another process
        R-->>K: returns when this process is picked again
    end
    K-->>T: return
    T-->>S: return
    S->>S: popa
    S->>CPU: iret — restores EIP, CS, EFLAGS (IF on again)
```

### 8.3 Why is the EOI sent BEFORE `scheduler_tick()`? ([src/interrupts/timer.c:14-27](src/interrupts/timer.c#L14-L27))

The PIC will not deliver another IRQ0 until it gets an **EOI (End Of Interrupt)**. `scheduler_tick()` may call `resched()` and switch to another process. That process may run for a long time before this handler continues. If the EOI were sent after `scheduler_tick()`, it would be delayed for that whole time. With no new ticks, there would be no preemption, and a CPU-bound process would run forever. Sending the EOI first avoids this.

### 8.4 Why `pusha` and `cld` in `irq0_stub`? ([src/interrupts/interrupts.S:29-30](src/interrupts/interrupts.S#L29-L30))

- **`pusha`**: the interrupt can arrive between any two instructions of a process. All 8 general registers must be kept exactly as they were, or the process breaks. `popa` restores them.
- **`cld`**: the C calling convention expects the direction flag to be clear when a function is called.

---

## 9. Memory manager

📍 **Feature starts:** [src/memory/memory.c:34](src/memory/memory.c#L34) `memory_init`. Interface: [src/memory/memory.h](src/memory/memory.h).

### 9.1 Memory map (real addresses from this build)

```mermaid
flowchart TB
    A["0x00000000 – 0x000FFFFF<br/>below 1 MB: BIOS, VGA (we do not use it)"]
    B["0x00100000 = 1 MB<br/>.text: multiboot header, code, read-only data"]
    C[".data: initialized globals"]
    D["0x001048c0 – 0x001095a8: .bss<br/>zeroed globals, including the 16 KB boot stack = pid 0's stack"]
    E["0x0010a000 = __kernel_end<br/>STACK AREA: 16 slots × 8 KB = 128 KB<br/>slot i starts at 0x10a000 + i × 0x2000"]
    F["0x0012a000<br/>HEAP AREA: 1 MB<br/>linked list of blocks"]
    G["0x0022a000 – 64 MB<br/>unused"]
    A --> B --> C --> D --> E --> F --> G
```

- `memory_init` ([src/memory/memory.c:34-45](src/memory/memory.c#L34-L45)): `stack_area = __kernel_end` ([line 36](src/memory/memory.c#L36)) and `heap_area = stack_area + 16 × 8192` ([line 39](src/memory/memory.c#L39)). The whole heap starts as **one big free block** ([lines 40-44](src/memory/memory.c#L40-L44)).
- The sizes come from [src/lib/config.h:14-15](src/lib/config.h#L14-L15).
- `mem` output right after boot (real):
  ```
  Stack area: 0x10a000, 16 slots of 8192 bytes, 0 in use
  Heap area:  0x12a000, 1048576 bytes, 1048560 free
    address      size       state  owner
    0x12a010     1048560    free   -
  ```
  1048576 − 1048560 = 16 bytes, the size of one block header.

### 9.2 Stack allocation and deallocation

**Data** ([src/memory/memory.c:17-18](src/memory/memory.c#L17-L18)): `stack_area` (the start address) and `stack_used[16]`, where 1 means the slot is in use.

| Function | Line | How |
|---|---|---|
| `stack_alloc()` | [49-61](src/memory/memory.c#L49-L61) | finds the first slot with `stack_used[i] == 0`, marks it 1, and returns `stack_area + i × 8192` (the **lowest** address of the slot). Returns NULL if all are taken. Interrupts are off while it searches. |
| `stack_free(base)` | [63-69](src/memory/memory.c#L63-L69) | slot index = `(base − stack_area) / 8192`, then `stack_used[i] = 0`. Ignores addresses that are not slots. |

Key points:

- **The stack grows downward on x86.** So a process starts with `esp` at the **top** of its slot: `stack + STACK_SIZE` ([src/process/process.c:103](src/process/process.c#L103)).
- Every slot has the same size, so this is O(1)-style bookkeeping with **no fragmentation**.
- pid 0 uses the 16 KB boot stack, not a slot. That's why `ps` shows its STACK as `0x0`.
- There are 16 slots, but at most 15 processes besides pid 0, so one slot is always spare.
- Who calls them: `stack_alloc` from `process_create` ([src/process/process.c:89](src/process/process.c#L89)). `stack_free` from `process_kill` ([src/process/process.c:134](src/process/process.c#L134)) and `process_reap` ([src/process/process.c:152](src/process/process.c#L152)).

### 9.3 The heap: data structure

Each block in the heap starts with a 16-byte **header** ([src/memory/memory.c:21-26](src/memory/memory.c#L21-L26)):

```c
typedef struct block {
    uint32_t      size;   /* bytes the user can use (header not counted) */
    int           free;   /* 1 = free, 0 = allocated                     */
    int           owner;  /* pid that allocated it, -1 if free           */
    struct block* next;   /* next block in memory                        */
} block_t;
```

The blocks form a **singly linked list in address order**. `heap_head` is the first block ([src/memory/memory.c:32](src/memory/memory.c#L32)). The pointer given to the user is `header + 16`.

```mermaid
flowchart LR
    H["heap_head"] --> B1["header<br/>size 64, used, pid 0"] --> B2["header<br/>size 128, FREE"] --> B3["header<br/>size 64, used, pid 0"] --> B4["header<br/>size 1048288, FREE"] --> N["NULL"]
```

The `owner` field is what lets the kernel **free all of a process's memory automatically** when it dies.

### 9.4 `kmalloc(size)`: best fit + split ([src/memory/memory.c:77-110](src/memory/memory.c#L77-L110))

📍 **Feature starts:** [src/memory/memory.c:77](src/memory/memory.c#L77)

```mermaid
flowchart TD
    A["kmalloc(size)"] --> B{"size == 0 ?"}
    B -- yes --> R0["return NULL"]
    B -- no --> C["round size up to a multiple of 8<br/>align8, memory.c:73-75, 82"]
    C --> D["irq_disable()"]
    D --> E["BEST FIT: walk the whole list, keep the<br/>SMALLEST free block with size ≥ request<br/>memory.c:86-89"]
    E --> F{"found one?"}
    F -- no --> R1["irq_restore, return NULL<br/>(out of memory)"]
    F -- yes --> G{"leftover ≥ 16 header + 16 bytes ?<br/>memory.c:96"}
    G -- yes --> H["SPLIT: make a new free block right after<br/>the used part, link it in<br/>memory.c:97-103"]
    G -- no --> I
    H --> I["free = 0, owner = getpid()<br/>memory.c:106-107"]
    I --> J["irq_restore<br/>return header address + 16"]
```

- **Why round to 8?** It keeps every block and header aligned.
- **Why best fit?** It uses the smallest hole that fits, so big holes stay available for big requests and less memory is wasted. This is the "optimized memory allocation" bonus.
- **Why `MIN_SPLIT` ([src/memory/memory.c:29](src/memory/memory.c#L29))?** If the leftover piece is too small to hold a header plus 16 bytes, splitting would create a useless block. So the whole block is given out instead.
- **Cost:** O(n). It must look at every block to find the best one. First fit would stop at the first block that fits.

### 9.5 `kfree(ptr)`: validate, free, merge ([src/memory/memory.c:125-145](src/memory/memory.c#L125-L145))

📍 **Feature starts:** [src/memory/memory.c:125](src/memory/memory.c#L125)

1. `target = ptr − 16` gives the header ([line 130](src/memory/memory.c#L130)).
2. **Validation** ([lines 133-139](src/memory/memory.c#L133-L139)): walk the list to check that `target` really is a block. If it isn't, or if it is already free, print `kfree: invalid or double free` and do nothing. This catches **double free** and garbage pointers.
3. Mark it free, owner −1 ([lines 141-142](src/memory/memory.c#L141-L142)).
4. `merge_free_blocks()` ([lines 113-123](src/memory/memory.c#L113-L123)): every time two **neighbouring** blocks are both free, the first one absorbs the second (`size += 16 + next.size`). It stays on the same block, because the new big block might be able to absorb the next one too.

Merging fights **external fragmentation**. Without it, the heap would turn into many small free pieces that can't serve a large request even when there's enough total free space.

```mermaid
flowchart LR
    subgraph BEFORE["before kfree(b)"]
        a1["a used"] --> b1["b used"] --> c1["c FREE"]
    end
    subgraph AFTER["after kfree(b) + merge"]
        a2["a used"] --> bc["b + c merged<br/>size = b + 16 + c"]
    end
    BEFORE --> AFTER
```

### 9.6 `kfree_all(pid)`: free on termination ([src/memory/memory.c:147-158](src/memory/memory.c#L147-L158))

This marks every used block whose `owner == pid` as free, then merges. It is called by `process_kill` ([src/process/process.c:124](src/process/process.c#L124)), so **a process that forgets to free its memory does not leak it**. This is exactly what the assignment asks: "free the allocated memory when a process terminates".

### 9.7 The `memtest` command, step by step (real output)

Code: [src/shell/shell.c:112-126](src/shell/shell.c#L112-L126)

```
free heap before: 1048560 bytes
a=0x12a010 (64)  b=0x12a060 (128)  c=0x12a0f0 (64)
freed b; best fit should reuse b's hole for 100 bytes:
d=0x12a060 (100) -> same address as b, best fit OK
kfree: invalid or double free of 0x12a060
free heap after: 1048560 bytes -> all merged back, OK
```

| Step | Heap (block: size) | Explanation |
|---|---|---|
| start | [FREE 1048560] | one big block |
| a = kmalloc(64) | [a 64][FREE 1048480] | split. a = 0x12a000 + 16 = 0x12a010 |
| b = kmalloc(128) | [a 64][b 128][FREE ...] | b = 0x12a010 + 64 + 16 = 0x12a060 |
| c = kmalloc(64) | [a][b][c 64][FREE ...] | c = 0x12a060 + 128 + 16 = 0x12a0f0 |
| kfree(b) | [a][**FREE 128**][c][FREE ...] | a and c are used, so there's nothing to merge |
| d = kmalloc(100) | [a][d 128][c][FREE ...] | 100 → 104 after alignment. The free blocks are 128 and the huge one. **Best fit picks 128.** 128 < 104 + 16 + 16 = 136, so no split. **d == b.** |
| kfree a, c, d | [FREE 1048560] | everything merges back into one block |
| kfree(d) again | unchanged | **double free detected** |

---

## 10. Process manager

📍 **Feature starts:** [src/process/process.c:13](src/process/process.c#L13) `process_init`. Interface: [src/process/process.h](src/process/process.h).

### 10.1 The PCB (Process Control Block): [src/process/process.h:17-31](src/process/process.h#L17-L31)

| Field | Line | Meaning |
|---|---|---|
| `pid` | [18](src/process/process.h#L18) | process id = its index in the table |
| `name[16]` | [19](src/process/process.h#L19) | e.g. "counter" |
| `state` | [20](src/process/process.h#L20) | one of the 6 states below |
| `priority` | [21](src/process/process.h#L21) | base priority, 1 (low) to 10 (high). 0 only for pid 0. |
| `eff_priority` | [22](src/process/process.h#L22) | effective priority. **The scheduler compares this one.** Aging raises it. |
| `esp` | [23](src/process/process.h#L23) | **the saved stack pointer = the saved context** (chapter 12) |
| `stack_base` | [24](src/process/process.h#L24) | lowest address of its 8 KB stack slot. NULL = none. |
| `entry` | [25](src/process/process.h#L25) | the function the process runs |
| `wake_tick` | [26](src/process/process.h#L26) | for SLEEPING: wake when `ticks` reaches this value |
| `cpu_ticks` | [27](src/process/process.h#L27) | how many ticks it has run. `volatile` because the timer interrupt changes it. |
| `has_msg`, `msg`, `msg_from` | [28-30](src/process/process.h#L28-L30) | the IPC mailbox (chapter 13) |

### 10.2 The process table and the null process

- `pcb_t proc_table[MAX_PROCS]` ([src/process/process.c:9](src/process/process.c#L9)): **16 PCBs in a fixed array** (`MAX_PROCS` at [src/lib/config.h:6](src/lib/config.h#L6)).
- `current_pid` ([src/process/process.c:10](src/process/process.c#L10)): the pid running right now.
- `process_init` ([src/process/process.c:13-24](src/process/process.c#L13-L24)):
  - clears the table, so every slot is `PR_FREE` (= 0);
  - **turns the already-running `kmain` into pid 0**, named "null", priority 0, state CURRENT, `stack_base = NULL` (it keeps the boot stack).

**Why have a null process?** The scheduler must always have something to run. pid 0 **never sleeps, never blocks and never exits**: `sleep` refuses for pid 0 ([src/scheduler/scheduler.c:132](src/scheduler/scheduler.c#L132)), `receive` refuses for pid 0 ([src/process/ipc.c:45-49](src/process/ipc.c#L45-L49)), and `kill` refuses pid 0 ([src/process/process.c:116](src/process/process.c#L116)). So pid 0 is always READY or CURRENT, and `pick_next` always finds something ([src/scheduler/scheduler.c:103](src/scheduler/scheduler.c#L103)). In our OS, pid 0 runs the shell.

### 10.3 States and transitions

States ([src/process/process.h:8-15](src/process/process.h#L8-L15)):

| State | Meaning | Required? |
|---|---|---|
| `PR_FREE` | empty table slot | ours |
| `PR_CURRENT` | running on the CPU now. **Exactly one process at a time.** | required |
| `PR_READY` | wants the CPU and is waiting for its turn | required |
| `PR_SLEEPING` | waiting for some number of ticks to pass (`sleep`) | **bonus: extra state** |
| `PR_BLOCKED` | waiting for a message (`receive`) | **bonus: extra state** |
| `PR_TERMINATED` | finished. Heap freed. Stack freed now or a little later. | required |

```mermaid
stateDiagram-v2
    [*] --> FREE
    FREE --> READY : process_create()
    READY --> CURRENT : resched() picks it
    CURRENT --> READY : quantum over or yield()
    CURRENT --> SLEEPING : sleep(n)
    SLEEPING --> READY : scheduler_tick(), wake_tick reached
    CURRENT --> BLOCKED : receive() with empty mailbox
    BLOCKED --> READY : send() to it
    CURRENT --> TERMINATED : process_exit() or kill
    READY --> TERMINATED : kill
    SLEEPING --> TERMINATED : kill
    BLOCKED --> TERMINATED : kill
    TERMINATED --> READY : slot reused by process_create()
```

**Every state change goes through one function**, `process_set_state` ([src/process/process.c:55-67](src/process/process.c#L55-L67)). It:

1. checks the move with `transition_ok` ([src/process/process.c:41-53](src/process/process.c#L41-L53)); an illegal move prints `[error] illegal transition` and is refused;
2. prints `[trace] pid N (name): OLD -> NEW` if trace is on ([lines 62-64](src/process/process.c#L62-L64); `trace on|off` → `process_set_trace`, [line 69](src/process/process.c#L69));
3. stores the new state.

The legal moves, as `transition_ok` defines them:

| To | Allowed from | Why |
|---|---|---|
| READY | FREE, TERMINATED | created (a slot is reused) |
| READY | CURRENT | preempted or yielded |
| READY | SLEEPING, BLOCKED | woken up |
| CURRENT | READY only | only the scheduler starts a process running |
| SLEEPING | CURRENT only | only a running process can call `sleep` |
| BLOCKED | CURRENT only | only a running process can call `receive` |
| TERMINATED | anything except FREE and TERMINATED | exit or kill |
| FREE | never | slots are cleared with `memset` instead |

Note: when a TERMINATED slot is reused, `process_create` clears the PCB with `memset` first ([src/process/process.c:96](src/process/process.c#L96)). So the trace actually shows `FREE -> READY`.

### 10.4 Process creation: `process_create(name, entry, priority)` ([src/process/process.c:73-108](src/process/process.c#L73-L108))

📍 **Feature starts:** [src/process/process.c:73](src/process/process.c#L73)

```mermaid
flowchart TD
    A["process_create(name, entry, prio)"] --> B["irq_disable()<br/>line 74"]
    B --> C["process_reap(): free stacks of dead processes<br/>line 79"]
    C --> D["find a slot 1..15 that is FREE or TERMINATED<br/>lines 81-86"]
    D -- none --> X1["return -1 (table full)<br/>line 87"]
    D -- found --> E["stack = stack_alloc()<br/>lines 89-90"]
    E -- NULL --> X2["return -1 (no stack slot)"]
    E -- ok --> F["clamp priority to 1..10<br/>lines 92-93"]
    F --> G["memset PCB to 0, fill pid, name,<br/>priority, eff_priority, stack_base, entry<br/>lines 95-102"]
    G --> H["esp = context_init_stack(stack + 8192)<br/>builds a fake saved context — line 103"]
    H --> I["process_set_state(pid, READY)<br/>line 105"]
    I --> J["irq_restore, return pid"]
```

The process **does not run yet**. It is only READY. It runs when the scheduler picks it ([chapter 12.6](#126-how-a-brand-new-process-starts-running)).

### 10.5 Process termination: `process_kill`, `process_exit`, `process_reap`

📍 **Feature starts:** [src/process/process.c:112](src/process/process.c#L112) `process_kill`

```mermaid
flowchart TD
    A["process_kill(pid)"] --> B{"pid in 1..15 ?<br/>line 116"}
    B -- no --> X["return -1 (pid 0 can never be killed)"]
    B -- yes --> C["irq_disable"]
    C --> D{"FREE or already TERMINATED ?<br/>lines 119-122"}
    D -- yes --> X
    D -- no --> E["1. kfree_all(pid): free its heap blocks<br/>line 124"]
    E --> F["2. state → TERMINATED<br/>line 125"]
    F --> G{"is it the running process?<br/>line 127"}
    G -- "yes (it called exit)" --> H["resched(): switch away, NEVER returns<br/>its stack is freed later by process_reap<br/>line 131"]
    G -- "no (killed by another)" --> I["3. stack_free(stack_base) now<br/>lines 134-135"]
    I --> J["irq_restore, return 0"]
```

- **`process_exit()`** ([src/process/process.c:140-142](src/process/process.c#L140-L142)) = `process_kill(current_pid)`. A process calls it on itself, and it never returns. `process_start` calls it automatically when a process's function returns ([src/scheduler/scheduler.c:27](src/scheduler/scheduler.c#L27)).
- **Why can't a process free its own stack?** At that moment the CPU is still **running on that stack**: `process_kill`, `resched` and `context_switch` all push data onto it. Marking memory free while it is still in use breaks the rule "never free memory that is in use". So the stack stays allocated until the process has switched away for good.
- **`process_reap()`** ([src/process/process.c:146-157](src/process/process.c#L146-L157)) frees the stack of every TERMINATED process that still has one. It skips `current_pid` (the caller), which is running and therefore not terminated. It is called by:
  - the shell whenever it is idle ([src/shell/shell.c:21](src/shell/shell.c#L21)),
  - the shell before every command ([src/shell/shell.c:132](src/shell/shell.c#L132)), so `ps` and `mem` are up to date,
  - `process_create` ([src/process/process.c:79](src/process/process.c#L79)), so freed slots can be reused.
- Why does `resched()` never return to a TERMINATED process? `pick_next` only chooses READY processes, or the current one if it is CURRENT ([src/scheduler/scheduler.c:98](src/scheduler/scheduler.c#L98)). A TERMINATED process is never chosen again.

### 10.6 Utility functions ([src/process/process.c:161-210](src/process/process.c#L161-L210))

| Function | Line | Returns |
|---|---|---|
| `getpid()` | [161](src/process/process.c#L161) | the running pid |
| `process_exists(pid)` | [163-166](src/process/process.c#L163-L166) | 1 if the pid is valid and not FREE or TERMINATED |
| `process_get_state(pid)` | [168-171](src/process/process.c#L168-L171) | its state |
| `process_get_priority(pid)` | [173-175](src/process/process.c#L173-L175) | its base priority, or −1 |
| `process_set_priority(pid, p)` | [177-183](src/process/process.c#L177-L183) | sets both base and effective priority. Refuses pid 0 and values outside 1..10. Shell: `prio` |
| `process_get_name(pid)` | [185-188](src/process/process.c#L185-L188) | its name |
| `process_count()` | [190-195](src/process/process.c#L190-L195) | the number of live processes |
| `state_name(s)` | [28-38](src/process/process.c#L28-L38) | "READY", "BLOCKED", ... |
| `process_print_table()` | [197-210](src/process/process.c#L197-L210) | the `ps` command |

Real `ps` output:

```
PID  NAME         STATE       PRIO  EFF   CPU      STACK
0    null         CURRENT     0     0     808      0x0
1    consumer     BLOCKED     5     5     0        0x10a000
2    forever      SLEEPING    3     3     0        0x10c000
```

pid 1 got slot 0 (0x10a000) and pid 2 got slot 1 (0x10c000 = 0x10a000 + 0x2000).

---

## 11. Scheduler: the policy (who runs next)

📍 **Feature starts:** the policy comment at [src/scheduler/scheduler.c:1-10](src/scheduler/scheduler.c#L1-L10), the code at [src/scheduler/scheduler.c:93](src/scheduler/scheduler.c#L93) `pick_next`

### 11.1 The policy in one sentence

> **Preemptive priority scheduling**: the READY process with the highest `eff_priority` runs. **Equal priorities take turns (round robin).** A process runs at most `time_quantum` ticks before the scheduler decides again. **Aging** slowly raises the priority of waiting processes so none waits forever.

Scheduler state ([src/scheduler/scheduler.c:16-19](src/scheduler/scheduler.c#L16-L19)):

| Variable | Meaning |
|---|---|
| `ticks` | timer ticks since boot (`volatile`, changed by the interrupt) |
| `time_quantum` | the length of a time slice, in ticks. Default 5 = 50 ms. |
| `quantum_left` | ticks left in the current process's slice |
| `aging_on` | 1 = aging enabled |

### 11.2 `pick_next()`: priority + round robin ([src/scheduler/scheduler.c:93-105](src/scheduler/scheduler.c#L93-L105))

```c
for (i = 1; i <= MAX_PROCS; i++) {
    int pid = (current_pid + i) % MAX_PROCS;          // current+1, current+2, ..., current
    if (state == READY || (pid == current_pid && state == CURRENT))
        if (best == -1 || eff_priority[pid] > eff_priority[best])   // strictly greater
            best = pid;
}
```

How round robin comes out of this:

- The search **starts just after the current process** and wraps around. The current process is checked **last**.
- A new candidate only wins if it is **strictly greater** (`>`). So among equal priorities, the **first one found after the current process** wins.
- The current process competes too, but because it comes last it only keeps the CPU if it is strictly better than everyone else.

**Example:** A (pid 1), B (pid 2) and C (pid 3) all have priority 5. The shell has priority 0.

| current | scan order | winner |
|---|---|---|
| 1 (A) | 2, 3, 4…15, 0, 1 | 2 (B): the first 5 found |
| 2 (B) | 3, 4…15, 0, 1, 2 | 3 (C) |
| 3 (C) | 4…15, 0, 1, 2, 3 | 1 (A) |

The order is A → B → C → A. That is round robin.

If a process with priority 8 is READY, it wins over all of them, every time. That is the priority part.

### 11.3 `scheduler_tick()`: runs on every tick ([src/scheduler/scheduler.c:108-128](src/scheduler/scheduler.c#L108-L128))

It runs inside the timer interrupt, so interrupts are off.

| Step | Lines | What happens |
|---|---|---|
| 0 | [110-111](src/scheduler/scheduler.c#L110-L111) | `ticks++`, and the running process's `cpu_ticks++` |
| 1 | [114-116](src/scheduler/scheduler.c#L114-L116) | **wake sleepers**: SLEEPING processes with `ticks >= wake_tick` become READY |
| 2 | [119-122](src/scheduler/scheduler.c#L119-L122) | **aging**: every 10 ticks, each READY process gets `eff_priority + 1` (up to 50) |
| 3 | [125-127](src/scheduler/scheduler.c#L125-L127) | `quantum_left--`. When it reaches 0, call `resched()` (**preemption**). |

### 11.4 Configurable time quantum

- `set_time_quantum(n)` ([src/scheduler/scheduler.c:145-148](src/scheduler/scheduler.c#L145-L148)) changes the quantum (minimum 1). Shell: `quantum 10` ([src/shell/shell.c:160-167](src/shell/shell.c#L160-L167)).
- The new value applies from the **next** `resched()`, which sets `quantum_left = time_quantum` ([src/scheduler/scheduler.c:60](src/scheduler/scheduler.c#L60)).
- Default: `DEFAULT_QUANTUM 5` ([src/lib/config.h:19](src/lib/config.h#L19)) = 50 ms.
- **Trade-off:** a small quantum gives better response time but more context switches (more overhead). A large quantum gives less overhead, but other processes wait longer. A very large quantum behaves like FCFS.

### 11.5 Aging (bonus)

**The problem it solves, starvation:** with pure priority scheduling, a low-priority process never runs while a higher one stays busy.

**How it works:**

- Every `AGING_INTERVAL` = 10 ticks ([src/lib/config.h:20](src/lib/config.h#L20)), every **READY** process gets `eff_priority++` ([src/scheduler/scheduler.c:119-122](src/scheduler/scheduler.c#L119-L122)). The cap is `MAX_EFF_PRIORITY` = 50 ([src/lib/config.h:11](src/lib/config.h#L11)).
- When a process **is picked**, its `eff_priority` drops back to its base `priority` ([src/scheduler/scheduler.c:61](src/scheduler/scheduler.c#L61)).
- Shell: `aging on|off` → `set_aging` ([src/scheduler/scheduler.c:142](src/scheduler/scheduler.c#L142)).

**Example:** the shell (priority 0) is waiting while `hog` (priority 8) uses the CPU.

```mermaid
flowchart LR
    T0["tick 0<br/>hog runs (8)<br/>shell READY, eff 0"] --> T1["tick 10<br/>shell eff 1"] --> T2["..."] --> T8["tick 80<br/>shell eff 8 = hog 8<br/>tie, shell is found first<br/>in the scan → shell runs"]
    T8 --> R["shell picked:<br/>eff reset to 0<br/>reads a key, yields<br/>→ hog runs again"]
```

- **With aging on:** the shell gets the CPU about every 0.8 s, so you can still type while the hog runs.
- **With aging off:** the shell's priority stays at 0 and never beats 8. It **starves** until the hog finishes. The `run_demo.sh` scene "without aging the shell starves" shows exactly this.

### 11.6 Sleep ([src/scheduler/scheduler.c:130-138](src/scheduler/scheduler.c#L130-L138))

📍 **Feature starts:** [src/scheduler/scheduler.c:130](src/scheduler/scheduler.c#L130)

`sleep(n)`: set `wake_tick = ticks + n`, change state to **SLEEPING**, then `resched()`. The process doesn't use the CPU while it sleeps. `scheduler_tick` makes it READY again once enough ticks have passed ([src/scheduler/scheduler.c:114-116](src/scheduler/scheduler.c#L114-L116)). pid 0 is never allowed to sleep ([line 132](src/scheduler/scheduler.c#L132)).

### 11.7 Where does `resched()` get called? (all the reasons a switch happens)

| Caller | Line | Reason |
|---|---|---|
| `scheduler_tick` | [src/scheduler/scheduler.c:127](src/scheduler/scheduler.c#L127) | quantum used up → **preemption** |
| `yield` | [src/scheduler/scheduler.c:76](src/scheduler/scheduler.c#L76) | gives up the CPU voluntarily (the shell when idle) |
| `sleep` | [src/scheduler/scheduler.c:135](src/scheduler/scheduler.c#L135) | the process is now SLEEPING |
| `receive` | [src/process/ipc.c:53](src/process/ipc.c#L53) | the process is now BLOCKED |
| `process_kill` (self) | [src/process/process.c:131](src/process/process.c#L131) | the process is now TERMINATED |

---

## 12. ⭐ Context switch (how we switch)

📍 **Feature starts:** [src/scheduler/context_switch.S:14](src/scheduler/context_switch.S#L14) `context_switch`, called only from [src/scheduler/scheduler.c:70](src/scheduler/scheduler.c#L70) inside `resched`. The related C code is [src/scheduler/scheduler.c:21-78](src/scheduler/scheduler.c#L21-L78), declared at [src/scheduler/scheduler.h:7-11](src/scheduler/scheduler.h#L7-L11).

### 12.1 What is a "context"?

A context is everything the CPU needs to continue a process exactly where it stopped:

- the general registers (eax, ebx, ecx, edx, esi, edi, ebp),
- the stack pointer (esp),
- the instruction pointer (eip),
- the flags (EFLAGS, including IF = interrupts enabled).

**Our design:** each process saves its registers **on its own stack**. The PCB stores **only one number, `esp`** ([src/process/process.h:23](src/process/process.h#L23)). That pointer leads to everything else.

### 12.2 `context_switch` line by line ([src/scheduler/context_switch.S](src/scheduler/context_switch.S))

C signature: `void context_switch(uint32_t *old_esp, uint32_t new_esp);` ([src/scheduler/scheduler.h:8](src/scheduler/scheduler.h#L8))

| Line | Instruction | Meaning |
|---|---|---|
| [15](src/scheduler/context_switch.S#L15) | `movl 4(%esp), %eax` | eax = first argument = `&old->esp` (where to save) |
| [16](src/scheduler/context_switch.S#L16) | `movl 8(%esp), %edx` | edx = second argument = `new->esp` (what to load) |
| [18-21](src/scheduler/context_switch.S#L18-L21) | `pushl %ebp, %ebx, %esi, %edi` | save the callee-saved registers on the **old** stack |
| [22](src/scheduler/context_switch.S#L22) | `pushfl` | save EFLAGS on the old stack |
| [24](src/scheduler/context_switch.S#L24) | `movl %esp, (%eax)` | **old->esp = esp**: the old process is now fully saved |
| [25](src/scheduler/context_switch.S#L25) | `movl %edx, %esp` | **esp = new->esp: THE SWITCH.** From here on we are on the new process's stack. |
| [27](src/scheduler/context_switch.S#L27) | `popfl` | restore the new process's EFLAGS |
| [28-31](src/scheduler/context_switch.S#L28-L31) | `popl %edi, %esi, %ebx, %ebp` | restore its registers (reverse order of the pushes) |
| [32](src/scheduler/context_switch.S#L32) | `ret` | pop the return address **from the new stack** and jump there: the new process continues |

```mermaid
sequenceDiagram
    participant A as Process A (old)
    participant CS as context_switch
    participant B as Process B (new)
    A->>CS: resched() calls context_switch(&A.esp, B.esp)
    Note over CS: push ebp, ebx, esi, edi, eflags on A's stack
    Note over CS: A.esp = esp (A is saved)
    Note over CS: esp = B.esp (now on B's stack)
    Note over CS: pop eflags, edi, esi, ebx, ebp from B's stack
    CS->>B: ret (pops B's return address)
    Note over B: B continues right after ITS OWN earlier call<br/>to context_switch, inside resched (scheduler.c:71).<br/>A new process lands in process_start instead.
```

**The key idea:** A calls `context_switch`, but the `ret` returns **into B**. Much later, some other process calls `context_switch` with A as the new process. Then the `ret` returns into A, just after [src/scheduler/scheduler.c:70](src/scheduler/scheduler.c#L70). From A's point of view, `context_switch` was an ordinary function call that took a long time.

### 12.3 Why only these 5 values?

- **ebx, esi, edi, ebp are callee-saved** in the x86 C calling convention (cdecl). C code that calls a function expects these four to be unchanged afterwards, so `context_switch` must save and restore them.
- **eax, ecx, edx are caller-saved.** The compiler already assumes any call can destroy them. Code that needs them after a call saves them itself, before the call. So we don't need to save them.
- **eip** is already on the stack: the `call context_switch` instruction pushed the return address. `ret` uses it.
- **esp** is saved in the PCB (line 24).
- **EFLAGS** is saved so every process keeps its own IF (interrupt enable) bit. A process switched away inside `resched` had interrupts off. A brand-new process must start with interrupts on (12.6).
- **Segment registers** are the same flat values for every process (chapter 6), so they don't need saving.
- **FPU/SSE registers:** the kernel is built with `-mgeneral-regs-only` ([src/Makefile:10](src/Makefile#L10)), so the compiler never uses them and there is nothing to save.
- **What about a process that was interrupted in the middle of its code, with live values in eax/ecx/edx?** Those values were already saved by `pusha` in `irq0_stub` (12.7).

### 12.4 `resched()`: the function that calls context_switch ([src/scheduler/scheduler.c:54-72](src/scheduler/scheduler.c#L54-L72))

**It must be called with interrupts OFF.**

```mermaid
flowchart TD
    A["resched()"] --> B["next = pick_next()<br/>line 56"]
    B --> C["quantum_left = time_quantum<br/>line 60 (fresh time slice)"]
    C --> D["next.eff_priority = next.priority<br/>line 61 (aging reset)"]
    D --> E{"next == current?<br/>line 63"}
    E -- yes --> R["return (the same process keeps running)"]
    E -- no --> F{"old.state == CURRENT?<br/>line 65"}
    F -- "yes (preempted / yielded)" --> G["old: CURRENT → READY<br/>line 66"]
    F -- "no (it is SLEEPING, BLOCKED<br/>or TERMINATED already)" --> H
    G --> H["next: READY → CURRENT<br/>line 67"]
    H --> I["current_pid = next<br/>line 68"]
    I --> J["context_switch(&old.esp, next.esp)<br/>line 70"]
    J --> K["...later, when old is picked again,<br/>execution continues here (line 71)"]
```

- **Why must interrupts be off?** If a timer tick arrived in the middle of `resched` (say, after line 68 but before line 70), `current_pid` would already name the new process while the CPU was still running the old one. A second, nested `resched` would then save registers into the wrong PCB. Interrupts are off on every path into `resched`: the timer interrupt gate clears IF, and `yield`, `sleep`, `receive` and `process_kill` call `irq_disable` first.
- **Why set `current_pid` before the switch (line 68)?** The new process's code reads `current_pid` immediately: `process_start` uses it to find its `entry` ([src/scheduler/scheduler.c:26](src/scheduler/scheduler.c#L26)), and `getpid()` returns it.
- **Why only change old to READY if it is CURRENT (line 65)?** When `resched` is called from `sleep`, `receive` or `process_exit`, the old process already has its new state (SLEEPING, BLOCKED or TERMINATED). That state must not be overwritten.

### 12.5 `yield()` ([src/scheduler/scheduler.c:74-78](src/scheduler/scheduler.c#L74-L78))

```c
flags = irq_disable();  resched();  irq_restore(flags);
```

This gives up the CPU voluntarily. The shell calls it whenever no key has been pressed ([src/shell/shell.c:22](src/shell/shell.c#L22)). That is how other processes get CPU time without waiting for the shell's quantum to run out. When this process is picked again, `resched` returns and `irq_restore` turns interrupts back on.

### 12.6 How a brand-new process starts running

**The problem:** `context_switch` always finishes with `popfl; pop×4; ret`. A new process has never run, so it has never called `context_switch`, and its stack is empty. What would those pops read?

**The solution:** `context_init_stack` ([src/scheduler/scheduler.c:41-51](src/scheduler/scheduler.c#L41-L51)) builds a **fake stack that looks as if the process had called `context_switch` before**. `process_create` calls it ([src/process/process.c:103](src/process/process.c#L103)) with the top of the new stack slot.

Example for pid 1 in slot 0 (stack 0x10a000 – 0x10c000, so the top is 0x10c000):

```
address     value            meaning
0x10bffc    0                fake return address of process_start (never used)
0x10bff8    process_start    'ret' (context_switch.S:32) jumps here
0x10bff4    0                ebp   ┐
0x10bff0    0                ebx   │ popped by context_switch.S:28-31
0x10bfec    0                esi   │
0x10bfe8    0                edi   ┘
0x10bfe4    0x202            EFLAGS  ← PCB.esp = 0x10bfe4, popped by popfl (line 27)
```

The values are written in the **same order that `context_switch` pushes**: ebp, ebx, esi, edi, then EFLAGS at the lowest address.

**Why EFLAGS = 0x202?**

- Bit 9 (0x200) = **IF = 1, interrupts on.** The new process starts through `ret`, not `iret`, so nothing else would turn interrupts on. With IF = 0 the timer could never preempt it, and it would keep the CPU forever.
- Bit 1 (0x002) is a reserved bit that must always be 1.

**Why the extra 0 at the top?** After `ret`, `esp` points at it. For `process_start`, that slot looks like the return address a normal `call` would have pushed. `process_start` never returns, so the value is never used.

**`process_start`** ([src/scheduler/scheduler.c:24-28](src/scheduler/scheduler.c#L24-L28)):

```c
proc_table[current_pid].entry();   // run the process's code, e.g. counter()
process_exit();                    // the function returned: terminate it
```

This is why demo functions can simply `return`: the process then terminates itself cleanly.

```mermaid
sequenceDiagram
    participant SH as shell (pid 0)
    participant PC as process_create
    participant CIS as context_init_stack
    participant R as resched
    participant CS as context_switch
    participant PS as process_start
    participant E as counter()
    SH->>PC: run counter
    PC->>CIS: stack + 8192
    CIS-->>PC: esp of fake frame
    Note over PC: state FREE → READY
    SH->>R: yield() → resched()
    R->>CS: context_switch(&shell.esp, counter.esp)
    Note over CS: popfl → IF = 1<br/>pop 4 zeros, ret → process_start
    CS->>PS: (ret)
    PS->>E: entry()
    E-->>PS: returns after 5 prints
    PS->>PS: process_exit() → kill self → resched (never returns)
```

### 12.7 Preemption: what the stack of a preempted process looks like

When the timer interrupts a running process such as `hog`, the switch happens **inside the interrupt handler**. Here is that process's stack at the moment of the switch (higher addresses at the top):

```
 ... hog's own frames (hog → use_cpu loop)
 EFLAGS (IF=1)          ┐
 CS = 0x08              │ pushed by the CPU on IRQ0 (same ring, so no SS/ESP)
 EIP (where hog was)    ┘
 eax ecx edx ebx esp ebp esi edi      ← pusha in irq0_stub (interrupts.S:29)
 return address → irq0_stub           ← call timer_handler (interrupts.S:31)
 return address → timer_handler, scheduler_tick frame
 return address → scheduler_tick, resched frame
 arguments + return address → resched ← call context_switch (scheduler.c:70)
 ebp ebx esi edi EFLAGS(IF=0)          ← context_switch pushes     ← PCB.esp
```

(With `-O2` the compiler may inline some C functions, so there may be fewer C frames. The order is the same.)

When the scheduler picks `hog` again, everything **unwinds in reverse**:

1. `context_switch` pops its 5 values and `ret`s into `resched`,
2. → `scheduler_tick` → `timer_handler` → back in `irq0_stub`,
3. `popa` restores all 8 registers,
4. `iret` restores EIP, CS and EFLAGS (IF = 1).

`hog` continues at the exact instruction where it was interrupted, as if nothing happened.

**Two kinds of switch, one mechanism:**

| | Voluntary (yield, sleep, receive, exit) | Preemptive (timer) |
|---|---|---|
| How it reaches `resched` | direct function call | IRQ0 → irq0_stub → timer_handler → scheduler_tick |
| Who saves eax/ecx/edx | not needed (the compiler treats them as clobbered by a call) | `pusha` in irq0_stub |
| Who saves eip | `call` | the CPU (interrupt) and `call` |
| How it comes back | `ret` chain | `ret` chain, then `popa` and `iret` |

### 12.8 A full example: two processes taking turns

```mermaid
sequenceDiagram
    participant A as hog A (pid 1)
    participant K as kernel (timer + resched)
    participant B as hog B (pid 2)
    Note over A: running, CURRENT
    K->>A: IRQ0 interrupts A
    Note over K: irq0_stub pusha on A's stack<br/>scheduler_tick: quantum_left = 0<br/>resched: pick_next → 2<br/>A CURRENT→READY, B READY→CURRENT
    K->>B: context_switch(&A.esp, B.esp)
    Note over B: B unwinds its own earlier interrupt:<br/>ret ... popa, iret → B runs
    B->>K: 5 ticks later IRQ0 interrupts B
    Note over K: same steps, pick_next → 1
    K->>A: context_switch(&B.esp, A.esp)
    Note over A: A unwinds: ret ... popa, iret<br/>A continues at the exact instruction
```

---

## 13. IPC: message passing

📍 **Feature starts:** [src/process/ipc.c:10](src/process/ipc.c#L10) `send`, [src/process/ipc.c:40](src/process/ipc.c#L40) `receive`. Interface: [src/process/ipc.h](src/process/ipc.h).

### 13.1 Design

Every PCB has a **mailbox that holds one message**: `has_msg`, `msg` and `msg_from` ([src/process/process.h:28-30](src/process/process.h#L28-L30)).

| Call | Blocking? | Lines | Behaviour |
|---|---|---|---|
| `send(to, msg)` | **never waits** | [10-38](src/process/ipc.c#L10-L38) | fails (−1) if the target doesn't exist, is pid 0, or its mailbox is full ([16-26](src/process/ipc.c#L16-L26)). Otherwise stores the message ([28-30](src/process/ipc.c#L28-L30)), and if the target is BLOCKED, makes it READY ([32-34](src/process/ipc.c#L32-L34)). |
| `receive(&from)` | **waits** if the mailbox is empty | [40-66](src/process/ipc.c#L40-L66) | while the mailbox is empty: become BLOCKED and `resched()` ([51-54](src/process/ipc.c#L51-L54)). Then take the message out and clear `has_msg` ([56-62](src/process/ipc.c#L56-L62)). |

- The `while` loop (not an `if`) re-checks the mailbox after waking up. That is the safe pattern for waiting.
- pid 0 may not call `receive` ([45-49](src/process/ipc.c#L45-L49)), because the null process must never block. You also can't `send` to pid 0, because it never reads its mailbox. A message sent to it would stay there forever, and every later send would fail.

### 13.2 The producer / consumer demo (`ipcdemo`)

Code: [src/shell/demo.c:51-69](src/shell/demo.c#L51-L69). Started at [src/shell/shell.c:178-182](src/shell/shell.c#L178-L182).

```mermaid
sequenceDiagram
    participant C as consumer
    participant K as kernel
    participant P as producer
    C->>K: receive() with empty mailbox
    Note over C: CURRENT → BLOCKED, resched
    P->>K: send(consumer, 1)
    Note over K: mailbox = 1, consumer BLOCKED → READY
    P->>P: sleep(30)
    K->>C: consumer picked, the while loop sees has_msg
    C->>C: prints "got 1 from pid P"
    C->>K: receive() again → BLOCKED
    Note over P,C: repeats for 2, 3, 4, 5
    P->>K: send(consumer, 0)
    C->>C: got 0 → break → returns → process_exit
```

If the mailbox is full, the producer retries with `sleep(1)` ([src/shell/demo.c:64](src/shell/demo.c#L64)).

Real output of `send` from the shell (pid 0 is the sender):

```
kacchiOS> send 1 42
sent
  [consumer pid 1] got 42 from pid 0
```

---

## 14. Shell and demo processes

### 14.1 The shell loop

📍 **Feature starts:** [src/shell/shell.c:187](src/shell/shell.c#L187) `shell_run` (called from [src/boot/kernel.c:32](src/boot/kernel.c#L32))

```mermaid
flowchart TD
    A["shell_run: print 'kacchiOS> '"] --> B["read_line()"]
    B --> C{"key waiting?<br/>serial_has_char"}
    C -- no --> D["process_reap()<br/>yield() → other processes run"]
    D --> C
    C -- yes --> E{"which key?"}
    E -- "Enter" --> F["line finished"]
    E -- "Backspace" --> G["erase one char"] --> C
    E -- "printable" --> H["store + echo"] --> C
    F --> I["run_command(line)<br/>split into argv, process_reap"]
    I --> J["strcmp chain → one handler"]
    J --> A
```

- `read_line` ([src/shell/shell.c:16-38](src/shell/shell.c#L16-L38)): the key idea is lines [20-24](src/shell/shell.c#L20-L24). When you aren't typing, the shell calls `yield()`. That's why the shell (pid 0) **never blocks**, but still lets other processes run.
- `split` ([src/shell/shell.c:41-50](src/shell/shell.c#L41-L50)) turns `"run hog 7"` into `{"run","hog","7"}`.
- `parse_int` ([src/shell/shell.c:55-64](src/shell/shell.c#L55-L64)) rejects input like `"abc"`, `"4x"` and numbers longer than 9 digits (which would overflow).
- `run_command` ([src/shell/shell.c:128-185](src/shell/shell.c#L128-L185)) picks the handler.

### 14.2 Commands

| Command | Line | Calls | Feature it shows |
|---|---|---|---|
| `help` | [73-91](src/shell/shell.c#L73-L91) | – | list of commands and demos |
| `ps` | [136](src/shell/shell.c#L136) | `process_print_table` | process table |
| `mem` | [137](src/shell/shell.c#L137) | `memory_print` | stacks + heap |
| `run <demo> [prio]` | [93-110](src/shell/shell.c#L93-L110) | `process_create` | creation |
| `memtest` | [112-126](src/shell/shell.c#L112-L126) | `kmalloc`, `kfree` | best fit, merge, double free |
| `uptime` | [140-141](src/shell/shell.c#L140-L141) | `get_ticks` | timer |
| `kill <pid>` | [142-146](src/shell/shell.c#L142-L146) | `process_kill` | termination |
| `prio <pid> <n>` | [147-152](src/shell/shell.c#L147-L152) | `process_set_priority` | utility function |
| `send <pid> <n>` | [153-159](src/shell/shell.c#L153-L159) | `send` | IPC |
| `quantum [n]` | [160-167](src/shell/shell.c#L160-L167) | `set_time_quantum` | configurable quantum |
| `aging on\|off` | [168-172](src/shell/shell.c#L168-L172) | `set_aging` | aging |
| `trace on\|off` | [173-177](src/shell/shell.c#L173-L177) | `process_set_trace` | state transitions |
| `ipcdemo` | [178-182](src/shell/shell.c#L178-L182) | 2 × `process_create` | IPC |
| `crash` | [183](src/shell/shell.c#L183) | divide by zero | exception handler |

### 14.3 Demo processes ([src/shell/demo.c](src/shell/demo.c))

The table of demos is at [src/shell/demo.c:79-86](src/shell/demo.c#L79-L86) (type `demo_t` at [src/shell/demo.h:5-9](src/shell/demo.h#L5-L9)).

| Demo | Line | What it does | What it proves |
|---|---|---|---|
| `counter` | [19-26](src/shell/demo.c#L19-L26) | prints 5 times with `sleep(50)` (0.5 s), then returns | round robin, SLEEPING, automatic exit |
| `hog` | [29-36](src/shell/demo.c#L29-L36) | `use_cpu(100)` × 5, never sleeps | preemption, priority, aging |
| `memuser` | [40-48](src/shell/demo.c#L40-L48) | allocates a, b, c, frees only b, sleeps 3 s, returns | automatic heap freeing on exit |
| `consumer` | [51-58](src/shell/demo.c#L51-L58) | `receive()` until it gets 0 | BLOCKED, IPC |
| `producer` | [61-69](src/shell/demo.c#L61-L69) | sends 1..5, then 0 | IPC |
| `forever` | [72-77](src/shell/demo.c#L72-L77) | prints every 2 s, never ends | `kill` |

`use_cpu(n)` ([src/shell/demo.c:13-16](src/shell/demo.c#L13-L16)) busy-waits until **this process** has used `n` more ticks of CPU time. It reads `cpu_ticks`, which is `volatile`, so the compiler reads it again on every loop (the timer interrupt changes it).

---

## 15. End-to-end traces

### 15.1 `trace on` + `run counter` (real output)

```
kacchiOS> run counter
[trace] pid 1 (counter): FREE -> READY            ← process_create (process.c:105)
created pid 1 (counter), priority 5
kacchiOS> [trace] pid 0 (null): CURRENT -> READY  ← shell yield → resched (scheduler.c:66)
[trace] pid 1 (counter): READY -> CURRENT         ← resched (scheduler.c:67), then context_switch → process_start
  [counter pid 1] count 1
[trace] pid 1 (counter): CURRENT -> SLEEPING      ← sleep(50) (scheduler.c:134)
[trace] pid 0 (null): READY -> CURRENT            ← back to the shell
[trace] pid 1 (counter): SLEEPING -> READY        ← 50 ticks later, scheduler_tick (scheduler.c:116)
[trace] pid 0 (null): CURRENT -> READY
[trace] pid 1 (counter): READY -> CURRENT
  [counter pid 1] count 2
   ... (same for 3, 4, 5) ...
  [counter pid 1] done
[trace] pid 1 (counter): CURRENT -> TERMINATED    ← counter returned → process_start → process_exit
[trace] pid 0 (null): READY -> CURRENT            ← resched from process_kill (process.c:131)
```

The whole story as one diagram:

```mermaid
sequenceDiagram
    participant U as You
    participant SH as shell pid 0
    participant PM as process manager
    participant SC as scheduler
    participant C as counter pid 1
    U->>SH: run counter
    SH->>PM: process_create(counter, prio 5)
    PM->>PM: slot 1, stack_alloc, context_init_stack, FREE→READY
    SH->>SC: yield() (no key typed)
    SC->>C: resched: pick_next = 1 (5 > 0), context_switch
    C->>C: process_start → counter() prints "count 1"
    C->>SC: sleep(50): CURRENT→SLEEPING, resched
    SC->>SH: pick_next = 0, context_switch
    Note over SC: 50 ticks later scheduler_tick: SLEEPING→READY
    SH->>SC: yield()
    SC->>C: context_switch back into counter
    Note over C: ... 5 times ...
    C->>PM: return → process_exit → process_kill(1)
    PM->>PM: kfree_all(1), CURRENT→TERMINATED
    PM->>SC: resched (never returns)
    SC->>SH: shell runs
    SH->>PM: process_reap(): stack_free(slot 0)
```

### 15.2 `run memuser`, then `mem` twice: automatic freeing

1. memuser runs `kmalloc(100)`, `kmalloc(2000)` and `kmalloc(300)`. All three blocks get `owner = memuser's pid` ([src/memory/memory.c:107](src/memory/memory.c#L107)).
2. It runs `kfree(b)` and then sleeps for 3 s ([src/shell/demo.c:45-47](src/shell/demo.c#L45-L47)).
3. The first `mem` shows **a and c still used, owner = its pid**, and 1 stack slot in use.
4. memuser returns → `process_exit` → `kfree_all(pid)` frees a and c ([src/process/process.c:124](src/process/process.c#L124)) and merges.
5. The second `mem` shows the heap back to **one free block** and **0 stacks in use** (the reaper freed the slot).

### 15.3 `aging on`, `run hog 3`, `run hog 8`, `ps`

- hog 8 gets most of the CPU, because it has the highest priority.
- hog 3 and the shell are READY and age. Every 10 ticks their EFF goes up by 1 (`ps` shows this in the EFF column).
- When their EFF catches up with 8, they get a turn, and their EFF resets.
- **Result:** nobody starves. With `aging off`, the shell (priority 0) can't even echo your typing until the hogs finish.

### 15.4 `crash`

`100 / 0` → CPU exception 0 → IDT[0] → `exception_0` stub ([src/interrupts/interrupts.S:41-48](src/interrupts/interrupts.S#L41-L48)) → `exception_handler(0)` ([src/interrupts/idt.c:73](src/interrupts/idt.c#L73)) →

```
*** KERNEL PANIC: exception 0 (Divide by zero) in pid 0 ***
```

and the CPU halts.

---

## 16. Safety: where and why interrupts are turned off

On a single CPU, "interrupts off" means "nobody else can run". Every function that changes shared data does it inside `irq_disable` / `irq_restore`:

| Shared data | Protected in |
|---|---|
| stack slots `stack_used[]` | `stack_alloc` [src/memory/memory.c:50](src/memory/memory.c#L50) (`stack_free` is only called while interrupts are already off) |
| heap list | `kmalloc` [83](src/memory/memory.c#L83), `kfree` [131](src/memory/memory.c#L131), `kfree_all` [149](src/memory/memory.c#L149), `heap_free_bytes` [163](src/memory/memory.c#L163), `memory_print` [173](src/memory/memory.c#L173) |
| process table | `process_create` [src/process/process.c:74](src/process/process.c#L74), `process_kill` [117](src/process/process.c#L117), `process_reap` [147](src/process/process.c#L147), `process_print_table` [199](src/process/process.c#L199) |
| scheduler state + switch | `yield` [src/scheduler/scheduler.c:75](src/scheduler/scheduler.c#L75), `sleep` [131](src/scheduler/scheduler.c#L131); the timer path is already off (interrupt gate) |
| mailbox | `send` [src/process/ipc.c:11](src/process/ipc.c#L11), `receive` [41](src/process/ipc.c#L41) |
| serial output (whole lines) | `kprintf` [src/lib/kprintf.c:38](src/lib/kprintf.c#L38) |

**Rule:** `resched()` and `context_switch()` are only ever reached with interrupts off.

---

## 17. Design decisions and limitations

### 17.1 Why we chose what we chose

| Decision | Reason |
|---|---|
| Fixed 8 KB stack slots | simple, fast, no fragmentation. Every process needs exactly one stack. |
| Best-fit heap with split + merge | wastes less memory than first fit. Merging prevents external fragmentation. |
| `owner` field on each heap block | lets `kfree_all` free a dead process's memory automatically |
| The saved context lives on the process's own stack, and the PCB keeps only `esp` | a tiny context switch (5 pushes and 5 pops). Works the same for a voluntary switch and an interrupt. |
| Priority + round robin + aging | priority gives important work the CPU, RR is fair among equals, and aging prevents starvation |
| All state changes go through `process_set_state` | one place to check that a move is legal and to trace it |
| EOI before `scheduler_tick` | ticks keep coming even after we switch away |
| `irq_enable` last at boot | no tick arrives before the subsystems are ready |
| Null process = shell, never blocks | the scheduler always has something to run |

### 17.2 Limitations (be honest if asked)

- **No paging or virtual memory, and no memory protection.** All processes share one address space, and any process could overwrite another's memory.
- **Everything runs in ring 0.** Processes call kernel functions directly. There are no system calls and no user mode.
- **No stack overflow detection.** There is no guard page below each 8 KB stack.
- **Fixed limits:** 16 processes, 8 KB stacks, 1 MB heap ([src/lib/config.h](src/lib/config.h)).
- **The heap is O(n):** best fit and `kfree` validation both walk the whole list.
- **Single CPU only.** Turning interrupts off is not a lock on a multi-core machine.
- **Polled serial input.** The shell keeps yielding in a loop instead of sleeping until a key interrupt arrives. That's why pid 0 has a large CPU count in `ps`.
- **The mailbox holds one `int`.** `send` fails when it's full instead of waiting.
- **pids are reused** after a process terminates.
- If the consumer is killed, the producer keeps retrying `send` forever.

### 17.3 How it could be improved

- Paging with a guard page under each stack.
- User mode with system calls (`int 0x80`).
- A multilevel feedback queue scheduler.
- Message queues instead of a one-slot mailbox.
- Interrupt-driven serial input, and `hlt` in the idle loop to save CPU.
- A free list or size classes for a faster heap.

---

## 18. Viva question bank

### General
1. **What did you build?** A memory manager, a process manager and a preemptive priority scheduler with a context switch, plus interrupts, a timer, IPC and a shell, on top of kacchiOS. (Chapter 1)
2. **How does the OS boot?** QEMU finds the Multiboot header ([src/boot/boot.S:2-6](src/boot/boot.S#L2-L6)), loads the kernel at 1 MB, and jumps to `start`. `start` sets up a stack, clears BSS and calls `kmain` ([src/boot/kernel.c:15](src/boot/kernel.c#L15)).
3. **Why is `irq_enable()` the last boot step?** A timer tick calls the scheduler. All subsystems must be ready before the first tick ([src/boot/kernel.c:29-30](src/boot/kernel.c#L29-L30)).
4. **What is the null process?** pid 0: `kmain` itself, running the shell. Priority 0. It never sleeps, blocks or exits, so the scheduler always has something to run ([src/process/process.c:13-24](src/process/process.c#L13-L24)).
5. **How does input and output work?** Through COM1 at port 0x3F8, by polling ([src/lib/serial.c](src/lib/serial.c)). QEMU connects it to the terminal.

### Memory manager
6. **How is memory laid out?** Kernel at 1 MB, then 16 × 8 KB stack slots at `__kernel_end`, then a 1 MB heap ([src/memory/memory.c:1-8](src/memory/memory.c#L1-L8), [34-45](src/memory/memory.c#L34-L45)).
7. **How is a stack allocated?** The first free entry in `stack_used[]` ([src/memory/memory.c:49-61](src/memory/memory.c#L49-L61)).
8. **Why does a process start at `stack + STACK_SIZE`?** x86 stacks grow downward ([src/process/process.c:103](src/process/process.c#L103)).
9. **What allocation algorithm do you use?** Best fit ([src/memory/memory.c:86-89](src/memory/memory.c#L86-L89)).
10. **Best fit vs first fit vs worst fit?** First fit takes the first block that fits (fast). Best fit takes the smallest that fits (less waste, but a full scan). Worst fit takes the largest.
11. **What is block splitting?** Cutting the unused rest of a large block into a new free block ([src/memory/memory.c:96-104](src/memory/memory.c#L96-L104)).
12. **What is merging (coalescing)? Why do it?** Joining neighbouring free blocks, to fight external fragmentation ([src/memory/memory.c:113-123](src/memory/memory.c#L113-L123)).
13. **Internal vs external fragmentation?** Internal: space wasted inside a block (alignment to 8, or a block not split). External: enough total free space exists, but no single piece is big enough.
14. **How do you detect a double free?** `kfree` walks the list. If the block is not found, or is already free, it prints an error ([src/memory/memory.c:133-139](src/memory/memory.c#L133-L139)).
15. **How is memory freed when a process terminates?** `kfree_all(pid)` uses each block's `owner` field ([src/memory/memory.c:147-158](src/memory/memory.c#L147-L158)), called from [src/process/process.c:124](src/process/process.c#L124). The stack is freed by `stack_free`.
16. **What is the header size, and where does the user pointer start?** 16 bytes. The user pointer is header + 16 (0x12a000 → 0x12a010).

### Process manager
17. **What is a PCB? What does yours contain?** [src/process/process.h:17-31](src/process/process.h#L17-L31) (chapter 10.1).
18. **What is the process table?** A fixed array of 16 PCBs. pid = index ([src/process/process.c:9](src/process/process.c#L9)).
19. **What states do you have?** FREE, CURRENT, READY, SLEEPING, BLOCKED, TERMINATED ([src/process/process.h:8-15](src/process/process.h#L8-L15)).
20. **How do you make sure state changes are correct?** All of them go through `process_set_state`, which checks `transition_ok` ([src/process/process.c:41-67](src/process/process.c#L41-L67)).
21. **Walk me through process creation.** Chapter 10.4, [src/process/process.c:73-108](src/process/process.c#L73-L108).
22. **Does `process_create` run the process?** No. It only makes it READY. The scheduler runs it later.
23. **What happens when a process's function returns?** `process_start` calls `process_exit` ([src/scheduler/scheduler.c:27](src/scheduler/scheduler.c#L27)).
24. **Why isn't the stack freed immediately when a process exits itself?** It is still running on that stack. `process_reap` frees it later ([src/process/process.c:127-132](src/process/process.c#L127-L132), [146-157](src/process/process.c#L146-L157)).
25. **Can you kill pid 0?** No ([src/process/process.c:116](src/process/process.c#L116)).
26. **Which utility functions do you have?** [src/process/process.c:161-210](src/process/process.c#L161-L210) (chapter 10.6).

### Scheduler
27. **What is your scheduling policy?** Preemptive priority scheduling, with round robin for equal priorities, a time quantum and aging ([src/scheduler/scheduler.c:1-10](src/scheduler/scheduler.c#L1-L10)).
28. **Preemptive or non-preemptive? How?** Preemptive. The timer calls `scheduler_tick`, and when the quantum runs out it calls `resched` ([src/scheduler/scheduler.c:125-127](src/scheduler/scheduler.c#L125-L127)).
29. **How is round robin achieved?** `pick_next` scans from current+1 and switches only on strictly higher priority ([src/scheduler/scheduler.c:93-105](src/scheduler/scheduler.c#L93-L105)).
30. **What is a time quantum? What is yours? Can it be changed?** The maximum ticks a process runs before rescheduling. Default 5 ticks = 50 ms. Change it with `quantum N` ([src/scheduler/scheduler.c:145-148](src/scheduler/scheduler.c#L145-L148)).
31. **What happens if the quantum is too small or too large?** Too small: too many switches (overhead). Too large: poor response, close to FCFS.
32. **What is starvation? What is aging?** A process waiting forever. Aging raises a waiting process's priority over time ([src/scheduler/scheduler.c:119-122](src/scheduler/scheduler.c#L119-L122)).
33. **Why two priority fields?** `priority` is the base value set by the user. `eff_priority` is the base plus aging, and is what the scheduler compares. It resets to the base when the process is picked ([src/scheduler/scheduler.c:61](src/scheduler/scheduler.c#L61)).
34. **How does `sleep` work?** It stores `wake_tick`, sets SLEEPING and calls resched. The tick handler wakes it ([src/scheduler/scheduler.c:130-138](src/scheduler/scheduler.c#L130-L138), [114-116](src/scheduler/scheduler.c#L114-L116)).
35. **How often does the timer fire? How did you set it?** 100 Hz. PIT divisor 1193182/100 = 11931 ([src/interrupts/timer.c:8-13](src/interrupts/timer.c#L8-L13)).
36. **Why send the EOI before `scheduler_tick`?** We may switch away and not return for a long time. Without an EOI the PIC sends no more ticks ([src/interrupts/timer.c:14-27](src/interrupts/timer.c#L14-L27)).

### ⭐ Context switch (Member 3: expect the deepest questions here)
37. **What is a context switch?** Saving the CPU state of the running process and loading another's, so the other one continues where it stopped.
38. **Where is the context saved?** On the process's own stack. The PCB stores only `esp` ([src/process/process.h:23](src/process/process.h#L23), [src/scheduler/context_switch.S:24](src/scheduler/context_switch.S#L24)).
39. **Explain `context_switch` line by line.** Chapter 12.2.
40. **Which instruction actually switches processes?** `movl %edx, %esp` ([src/scheduler/context_switch.S:25](src/scheduler/context_switch.S#L25)). From then on we are on the new stack.
41. **Why is it written in assembly?** C cannot set `esp` directly or control exactly which registers are pushed and popped.
42. **Why save only ebp, ebx, esi, edi?** They are callee-saved under cdecl. eax, ecx and edx are caller-saved, and an interrupted process's eax, ecx and edx were already saved by `pusha` (chapter 12.3).
43. **Where is EIP saved?** As the return address pushed by `call context_switch`. On an interrupt, the CPU also pushes the interrupted EIP.
44. **Why save EFLAGS?** So each process keeps its own interrupt flag. A new process must start with IF = 1 (0x202).
45. **Why don't you save FPU/SSE registers?** The kernel is compiled with `-mgeneral-regs-only` ([src/Makefile:10](src/Makefile#L10)), so they are never used.
46. **How does a new process run for the first time?** `context_init_stack` builds a fake frame. `ret` lands in `process_start` ([src/scheduler/scheduler.c:41-51](src/scheduler/scheduler.c#L41-L51), [24-28](src/scheduler/scheduler.c#L24-L28)).
47. **Why is EFLAGS 0x202 in the fake frame?** IF = 1, so the timer can preempt the new process. Bit 1 is reserved and always 1.
48. **What if it were 0 instead?** The process would run with interrupts off. The timer could never preempt it, and it would keep the CPU until it slept or blocked.
49. **Why is there an extra 0 at the top of the fake stack?** It is a fake return address for `process_start`, so the stack looks like a normal call. It is never used, because `process_start` never returns.
50. **Where does `context_switch` return to?** Into the **new** process: either right after its own earlier `context_switch` call in `resched` ([src/scheduler/scheduler.c:71](src/scheduler/scheduler.c#L71)), or into `process_start` if it is new.
51. **Why must interrupts be off in `resched`?** A tick in the middle could start a second resched while `current_pid` and the stacks disagree. The registers would be saved into the wrong PCB.
52. **Why is `current_pid` set before `context_switch`?** The new process reads it immediately, in `process_start` and `getpid` ([src/scheduler/scheduler.c:68](src/scheduler/scheduler.c#L68)).
53. **Voluntary switch vs preemption?** Chapter 12.7 table. Same `resched` and `context_switch`. Preemption arrives through the interrupt, with `pusha` and `iret` around it.
54. **Describe the stack of a preempted process.** Chapter 12.7.
55. **What does `yield()` do?** It disables interrupts, calls `resched`, then restores interrupts ([src/scheduler/scheduler.c:74-78](src/scheduler/scheduler.c#L74-L78)).
56. **What if `pick_next` returns the same process?** `resched` returns without switching. Only the quantum and eff_priority are reset ([src/scheduler/scheduler.c:63](src/scheduler/scheduler.c#L63)).
57. **What is the cost of your context switch?** 5 pushes, 2 moves and 5 pops, plus `ret`. There is no TLB flush, because there is no paging.

### Interrupts
58. **What is the GDT and why do you need it?** The segment table. We use flat segments (0x08 code, 0x10 data). The IDT needs a code selector ([src/interrupts/gdt.c:33-41](src/interrupts/gdt.c#L33-L41)).
59. **Why the far jump in `gdt_flush`?** CS can only be reloaded with a far jump ([src/interrupts/interrupts.S:15](src/interrupts/interrupts.S#L15)).
60. **What is the IDT?** 256 handler addresses. 0-31 are exceptions, 32 is the timer ([src/interrupts/idt.c:38-49](src/interrupts/idt.c#L38-L49)).
61. **Why remap the PIC?** By default IRQ0-7 use vectors 8-15, which collide with CPU exceptions ([src/interrupts/idt.c:51-59](src/interrupts/idt.c#L51-L59)).
62. **What happens on divide by zero?** Exception 0 → stub → `exception_handler` → panic message → halt ([src/interrupts/idt.c:73-77](src/interrupts/idt.c#L73-L77)).
63. **How do you protect shared data?** Interrupts off with `irq_disable`/`irq_restore` (single CPU) ([src/interrupts/interrupts.h](src/interrupts/interrupts.h)). See chapter 16.
64. **Why `irq_restore` instead of a plain `sti`?** These calls nest. Interrupts must only come back on if they were on before.

### IPC
65. **How does your IPC work?** One-message mailbox. `send` doesn't wait. `receive` blocks ([src/process/ipc.c](src/process/ipc.c)).
66. **What happens if the mailbox is full?** `send` returns −1, and the caller retries ([src/shell/demo.c:64](src/shell/demo.c#L64)).
67. **Why can't pid 0 receive?** The null process must never block ([src/process/ipc.c:45-49](src/process/ipc.c#L45-L49)).
68. **Why a `while` and not an `if` in `receive`?** It re-checks the condition after waking up (safe waiting) ([src/process/ipc.c:51](src/process/ipc.c#L51)).

---

## 19. Function index

| Function | File:line | One line |
|---|---|---|
| `start` | [src/boot/boot.S:18](src/boot/boot.S#L18) | entry point: stack, clear BSS, call kmain |
| `kmain` | [src/boot/kernel.c:15](src/boot/kernel.c#L15) | boot order, then becomes pid 0 |
| `serial_init` / `putc` / `getc` / `has_char` | [src/lib/serial.c:25](src/lib/serial.c#L25) / [39](src/lib/serial.c#L39) / [57](src/lib/serial.c#L57) / [62](src/lib/serial.c#L62) | COM1 driver |
| `kprintf` | [src/lib/kprintf.c:34](src/lib/kprintf.c#L34) | formatted output, interrupts off |
| `gdt_init` | [src/interrupts/gdt.c:33](src/interrupts/gdt.c#L33) | flat GDT |
| `gdt_flush` | [src/interrupts/interrupts.S:6](src/interrupts/interrupts.S#L6) | lgdt + reload segments |
| `idt_init` | [src/interrupts/idt.c:38](src/interrupts/idt.c#L38) | fill + load IDT |
| `idt_load` | [src/interrupts/interrupts.S:20](src/interrupts/interrupts.S#L20) | lidt |
| `pic_init` | [src/interrupts/idt.c:53](src/interrupts/idt.c#L53) | remap IRQs to 32-47, unmask the timer |
| `exception_handler` | [src/interrupts/idt.c:73](src/interrupts/idt.c#L73) | panic + halt |
| `irq0_stub` | [src/interrupts/interrupts.S:28](src/interrupts/interrupts.S#L28) | timer entry: pusha, call, popa, iret |
| `timer_init` | [src/interrupts/timer.c:8](src/interrupts/timer.c#L8) | PIT at 100 Hz |
| `timer_handler` | [src/interrupts/timer.c:23](src/interrupts/timer.c#L23) | EOI, then scheduler_tick |
| `irq_disable` / `irq_restore` | [src/interrupts/interrupts.h:12](src/interrupts/interrupts.h#L12) / [19](src/interrupts/interrupts.h#L19) | critical sections |
| `memory_init` | [src/memory/memory.c:34](src/memory/memory.c#L34) | set up stack area + heap |
| `stack_alloc` / `stack_free` | [src/memory/memory.c:49](src/memory/memory.c#L49) / [63](src/memory/memory.c#L63) | stack slots |
| `kmalloc` | [src/memory/memory.c:77](src/memory/memory.c#L77) | best fit + split |
| `merge_free_blocks` | [src/memory/memory.c:113](src/memory/memory.c#L113) | coalesce neighbours |
| `kfree` | [src/memory/memory.c:125](src/memory/memory.c#L125) | validate, free, merge |
| `kfree_all` | [src/memory/memory.c:147](src/memory/memory.c#L147) | free all of a pid's blocks |
| `memory_print` | [src/memory/memory.c:170](src/memory/memory.c#L170) | `mem` command |
| `process_init` | [src/process/process.c:13](src/process/process.c#L13) | kmain → pid 0 |
| `transition_ok` | [src/process/process.c:41](src/process/process.c#L41) | legal state moves |
| `process_set_state` | [src/process/process.c:55](src/process/process.c#L55) | change + check + trace |
| `process_create` | [src/process/process.c:73](src/process/process.c#L73) | new process, READY |
| `process_kill` | [src/process/process.c:112](src/process/process.c#L112) | terminate + free memory |
| `process_exit` | [src/process/process.c:140](src/process/process.c#L140) | kill self |
| `process_reap` | [src/process/process.c:146](src/process/process.c#L146) | free stacks of dead processes |
| `process_print_table` | [src/process/process.c:197](src/process/process.c#L197) | `ps` command |
| `process_start` | [src/scheduler/scheduler.c:24](src/scheduler/scheduler.c#L24) | ⭐ first code of every new process |
| `context_init_stack` | [src/scheduler/scheduler.c:41](src/scheduler/scheduler.c#L41) | ⭐ fake first context |
| `resched` | [src/scheduler/scheduler.c:54](src/scheduler/scheduler.c#L54) | ⭐ pick + switch |
| `yield` | [src/scheduler/scheduler.c:74](src/scheduler/scheduler.c#L74) | ⭐ voluntary switch |
| `context_switch` | [src/scheduler/context_switch.S:14](src/scheduler/context_switch.S#L14) | ⭐ save/load registers |
| `scheduler_init` | [src/scheduler/scheduler.c:82](src/scheduler/scheduler.c#L82) | reset scheduler state |
| `pick_next` | [src/scheduler/scheduler.c:93](src/scheduler/scheduler.c#L93) | priority + round robin |
| `scheduler_tick` | [src/scheduler/scheduler.c:108](src/scheduler/scheduler.c#L108) | wake, age, preempt |
| `sleep` | [src/scheduler/scheduler.c:130](src/scheduler/scheduler.c#L130) | SLEEPING for n ticks |
| `set_time_quantum` | [src/scheduler/scheduler.c:145](src/scheduler/scheduler.c#L145) | configurable quantum |
| `send` / `receive` | [src/process/ipc.c:10](src/process/ipc.c#L10) / [40](src/process/ipc.c#L40) | IPC |
| `shell_run` | [src/shell/shell.c:187](src/shell/shell.c#L187) | shell main loop |
| `read_line` | [src/shell/shell.c:16](src/shell/shell.c#L16) | input with yield while idle |
| `run_command` | [src/shell/shell.c:128](src/shell/shell.c#L128) | command dispatch |
