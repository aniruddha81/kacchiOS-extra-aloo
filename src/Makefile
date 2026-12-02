# Makefile for kacchiOS
CC = gcc
LD = ld
AS = as

CFLAGS = -m32 -ffreestanding -O2 -Wall -Wextra -nostdinc -fno-builtin \
         -fno-stack-protector -fno-pie -fno-pic -mgeneral-regs-only \
         -fno-tree-loop-distribute-patterns -I.
ASFLAGS = --32
LDFLAGS = -m elf_i386

OBJS = boot.o interrupts.o context_switch.o kernel.o serial.o string.o \
       kprintf.o gdt.o idt.o timer.o memory.o process.o scheduler.o \
       ipc.o shell.o demo.o

all: kernel.elf

kernel.elf: $(OBJS)
	$(LD) $(LDFLAGS) -T link.ld -o $@ $^

%.o: %.c *.h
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
	rm -f *.o kernel.elf

.PHONY: all run run-vga debug clean