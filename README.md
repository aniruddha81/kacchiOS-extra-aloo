# 🍚 kacchiOS

A minimal, educational baremetal operating system, extended with a memory manager, a process manager and a preemptive scheduler for the CSE 3202 (Operating Systems Sessional) lab project.

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-x86-lightgrey.svg)]()

## 📖 Overview

kacchiOS boots via Multiboot (GRUB/QEMU) and talks to you over the serial port (COM1). On top of the original base we added:

- ✅ **Memory manager**: 8 KB stack slots per process, plus a 1 MB heap with best-fit allocation and merging of free blocks. Memory is freed automatically when a process terminates.
- ✅ **Process manager**: a process table of 16 PCBs, process creation and termination, checked state transitions, and utility functions.
- ✅ **Process states**: FREE, CURRENT, READY, SLEEPING, BLOCKED, TERMINATED.
- ✅ **Scheduler**: preemptive priority scheduling, round robin among equal priorities, a configurable time quantum, and aging.
- ✅ **Context switch**: an assembly routine that saves and restores registers on each process's own stack.
- ✅ **Interrupts**: GDT, IDT, PIC remapping, PIT timer at 100 Hz, and a panic message on CPU exceptions.
- ✅ **IPC**: a one-message mailbox per process (`send` / `receive`).
- ✅ **Shell**: run by the null process (pid 0), with a command for every feature.

## 🚀 Quick Start

### Prerequisites

```bash
# On Ubuntu/Debian
sudo apt-get install build-essential qemu-system-x86 gcc-multilib

# On Arch Linux
sudo pacman -S base-devel qemu gcc-multilib
```

### Build and Run

All source code and the Makefile are in `src/`:

```bash
cd src
make clean
make
make run
```

You should see:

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

To quit QEMU, press `Ctrl+C` in the terminal.

## 💻 Shell Commands

| Command | What it does |
|---------|--------------|
| `help` | List commands and demo processes |
| `ps` | Show the process table |
| `mem` | Show the memory map, stack slots and heap blocks |
| `memtest` | Heap test: best fit, merging, double-free detection |
| `run <demo> [prio]` | Start a demo process (priority 1-10, default 5) |
| `kill <pid>` | Terminate a process |
| `prio <pid> <n>` | Change a process's priority |
| `send <pid> <n>` | Send message `n` to a process |
| `ipcdemo` | Start a consumer and a producer process |
| `quantum [n]` | Show or set the time quantum (in ticks of 10 ms) |
| `aging on\|off` | Turn aging on or off |
| `trace on\|off` | Print every process state transition |
| `uptime` | Timer ticks since boot |
| `crash` | Divide by zero, to show the exception handler (halts the OS) |

### Demo processes

| Demo | Shows |
|------|-------|
| `counter` | Prints 5 times with `sleep()`: round robin, SLEEPING, automatic exit |
| `hog` | CPU-bound, never sleeps: preemption, priority, aging |
| `memuser` | Allocates heap and exits without freeing: automatic cleanup |
| `consumer` / `producer` | Message passing, BLOCKED state |
| `forever` | Never ends: use `kill` |

Try: `trace on`, `run counter`, `run counter`, `ps`.

## 📁 Project Structure

```
kacchiOS/
├── src/
│   ├── boot/
│   │   ├── boot.S              # Multiboot header and entry point
│   │   ├── link.ld             # Linker script
│   │   └── kernel.c            # kmain: boot order, then becomes pid 0
│   ├── memory/
│   │   └── memory.c/h          # Memory manager: stack slots + best-fit heap
│   ├── process/
│   │   ├── process.c/h         # Process manager: PCB table, create, kill
│   │   └── ipc.c/h             # send / receive
│   ├── scheduler/
│   │   ├── scheduler.c/h       # resched, policy, quantum, aging, sleep
│   │   └── context_switch.S    # The context switch
│   ├── interrupts/
│   │   ├── gdt.c/h             # Global Descriptor Table
│   │   ├── idt.c/h             # Interrupt table, PIC, exception handler
│   │   ├── interrupts.S        # Assembly interrupt entry points
│   │   ├── interrupts.h        # irq_disable / irq_restore
│   │   └── timer.c/h           # PIT timer
│   ├── lib/
│   │   ├── config.h            # All tunable numbers (quantum, stack size, ...)
│   │   ├── kprintf.c/h         # Minimal printf
│   │   ├── serial.c/h          # Serial port driver (COM1)
│   │   ├── string.c/h          # String and memory functions
│   │   └── io.h, types.h       # Port I/O and basic types
│   ├── shell/
│   │   ├── shell.c/h           # Command shell
│   │   └── demo.c/h            # Demo processes
│   └── Makefile
├── docs/                   # Checklist, project report, contributions
├── video/                  # Demo video
├── LICENSE
└── README.md
```

## 🛠️ Makefile Targets

Run these from `src/`:

| Command | Description |
|---------|-------------|
| `make` | Build `kernel.elf` |
| `make run` | Run in QEMU (serial console, stops instead of rebooting on a crash) |
| `make run-vga` | Run in QEMU with a VGA window |
| `make debug` | Run paused, waiting for GDB on port 1234 |
| `make clean` | Remove build artifacts |

## ⚙️ Configuration

Edit `src/config.h` and rebuild:

| Setting | Default | Meaning |
|---------|---------|---------|
| `MAX_PROCS` | 16 | Size of the process table |
| `STACK_SIZE` | 8192 | Stack bytes per process |
| `HEAP_SIZE` | 1 MB | Shared heap size |
| `TIMER_HZ` | 100 | Timer interrupts per second |
| `DEFAULT_QUANTUM` | 5 | Ticks a process runs before the scheduler runs again |
| `AGING_INTERVAL` | 10 | Every this many ticks, each waiting process gains +1 priority |

## 👥 Team

| Member | Name | Part |
|--------|------|------|
| 1 | [Lubna Sadia](https://github.com/lubna-sadia) | Memory manager |
| 2 | [Partho Protim Das](https://github.com/partho-codec) | Process manager |
| 3 | [Aniruddha Roy](https://github.com/aniruddha81) | Context switch |
| 4 | [Farzana Faiza Borno](https://github.com/Farzana-Faiza-Borno) | Interrupts and timer |
| 5 | [Hridika Mejabin Arobi](https://github.com/hmArobi) | Scheduling policy and IPC |
| 6 | [Ummey Rukaiya](https://github.com/Ummey-Rukaiya) | Shell, demos, integration |

## 📚 Learning Resources

- [XINU OS](https://xinu.cs.purdue.edu/) - Educational OS similar to kacchiOS
- [OSDev Wiki](https://wiki.osdev.org/) - Comprehensive OS development guide
- [The Little OS Book](https://littleosbook.github.io/) - Practical OS development
- [Operating Systems: Three Easy Pieces](https://pages.cs.wisc.edu/~remzi/OSTEP/) - OS concepts textbook

## 📄 License

This project is licensed under the MIT License. Based on [kacchiOS](https://github.com/farhan-shakib/kacchiOS).
