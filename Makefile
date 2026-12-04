CC ?= gcc
LD ?= ld
CFLAGS = -m32 -std=gnu11 -O2 -ffreestanding -fno-stack-protector -fno-pic -fno-pie -fno-builtin -Wall -Wextra -Wno-unused-parameter
LDFLAGS = -m elf_i386 -T linker.ld -nostdlib

.PHONY: all clean run run-audio check
all: build/black-apple.iso

build:
	mkdir -p build/iso/boot/grub

build/entry.o: boot/entry.S | build
	$(CC) -m32 -c $< -o $@

build/kernel.o: kernel/kernel.c | build
	$(CC) $(CFLAGS) -c $< -o $@

kernel.elf: build/entry.o build/kernel.o linker.ld
	$(LD) $(LDFLAGS) -o $@ build/entry.o build/kernel.o

build/black-apple.iso: kernel.elf grub/grub.cfg | build
	cp kernel.elf build/iso/boot/kernel.elf
	cp grub/grub.cfg build/iso/boot/grub/grub.cfg
	grub-mkrescue -o $@ build/iso

run: build/black-apple.iso
	qemu-system-i386 -cdrom $< -m 64M -serial stdio -display gtk

run-audio: build/black-apple.iso
	qemu-system-i386 -cdrom $< -m 64M -serial stdio -display gtk -audiodev pa,id=speaker -machine pcspk-audiodev=speaker

check: kernel.elf
	grub-file --is-x86-multiboot2 kernel.elf
	file kernel.elf

clean:
	rm -rf build kernel.elf
