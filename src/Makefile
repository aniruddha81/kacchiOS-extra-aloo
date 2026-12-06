# Makefile for kacchiOS
CC = gcc
LD = ld
AS = as

# Source folders. Each one is also an include path, so "#include "memory.h"" works everywhere.
DIRS = boot interrupts memory process scheduler lib shell

CFLAGS = -m32 -ffreestanding -O2 -Wall -Wextra -nostdinc -fno-builtin \
         -fno-stack-protector -fno-pie -fno-pic -mgeneral-regs-only \
         -fno-tree-loop-distribute-patterns $(addprefix -I,$(DIRS))
ASFLAGS = --32
LDFLAGS = -m elf_i386

OBJS = boot/boot.o interrupts/interrupts.o scheduler/context_switch.o boot/kernel.o \
       lib/serial.o lib/string.o lib/kprintf.o \
       interrupts/gdt.o interrupts/idt.o interrupts/timer.o \
       memory/memory.o process/process.o scheduler/scheduler.o \
       process/ipc.o shell/shell.o shell/demo.o

HEADERS = $(wildcard $(addsuffix /*.h,$(DIRS)))

all: kernel.elf

kernel.elf: $(OBJS) boot/link.ld
	$(LD) $(LDFLAGS) -T boot/link.ld -o $@ $(OBJS)

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(AS) $(ASFLAGS) $< -o $@

run: kernel.elf
	qemu-system-i386 -kernel kernel.elf -m 64M -serial stdio -display none -no-reboot

run-vga: kernel.elf
	qemu-system-i386 -kernel kernel.elf -m 64M -serial mon:stdio -no-reboot

debug: kernel.elf
	qemu-system-i386 -kernel kernel.elf -m 64M -serial stdio -display none -no-reboot -s -S &
	@echo "Waiting for GDB connection on port 1234..."
	@echo "In another terminal run: gdb -ex 'target remote localhost:1234' -ex 'symbol-file kernel.elf'"

clean:
	rm -f $(OBJS) kernel.elf

.PHONY: all run run-vga debug clean
