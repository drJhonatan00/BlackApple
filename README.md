# BLACK APPLE // a tiny audiovisual OS in C

A compact freestanding system that boots through GRUB (BIOS or UEFI when GRUB is installed). The demo is a monochrome, procedural homage to the visual mood of *Bad Apple!!*: a dancing silhouette, raster typography and a square-wave soundtrack synthesized through the PC speaker.

## Included

- Multiboot2 ELF32 kernel, minimal x86 assembly entry point, and linear framebuffer requested from GRUB.
- Cooperative scheduler with three explicit state-machine tasks: art, music, and HUD.
- 64 KiB bump allocator without `malloc` or libc.
- Minimal RAM filesystem with `README.TXT` and `SCORE.TXT`.
- Direct framebuffer drawing and PIT channel 2 + port `0x61` audio, without a sound library.
- COM1 serial diagnostics.

This is not the original *Bad Apple!!* video or soundtrack and includes no copyrighted source material. The visuals and melody are generated in real time as a small original demoscene-style piece.

## Build and run

Host requirements: GCC with `-m32` support, binutils (`ld`, `objcopy`), GRUB (`grub-mkrescue`, `grub-file`), and xorriso. To run the demo, install QEMU for x86 with PC-speaker support. On Debian/Ubuntu, for example:

```sh
sudo apt install gcc binutils grub-pc-bin grub-common xorriso qemu-system-x86
```

Then:

```sh
make                 # build kernel.elf and build/black-apple.iso
make check           # validate the Multiboot2 ELF (requires grub-file)
make run             # launch QEMU; press Ctrl+C to exit
make run-audio        # launch QEMU with PC-speaker audio enabled
make clean
```

Audio output may depend on QEMU's host audio backend. The ISO can also be used in a VM. Do not write it to a disk containing data you need. For UEFI, use OVMF firmware and a GRUB build with Multiboot2 support.

## Portability and limitations

The kernel asks the bootloader for an 800×600×32 linear framebuffer. If the bootloader does not provide one, the kernel prints an error over serial and halts. The scheduler is intentionally cooperative, not preemptive: the challenge asks for a tiny scheduler, and this demo yields among three task state machines. Audio uses the legacy PC speaker, not a modern sound card.

## Files

- `boot/entry.S` — Multiboot2 header and initial stack.
- `kernel/kernel.c` — framebuffer, tiny font, scheduler, scene, audio, heap, and RAMFS.
- `linker.ld`, `grub/grub.cfg`, and `Makefile` — kernel and ISO build.

Licensed under MIT; see `LICENSE`.

<!-- watashi wa watashi sore dake -->
