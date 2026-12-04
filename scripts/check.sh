#!/bin/sh
set -eu
for tool in gcc ld grub-file grub-mkrescue xorriso; do
    command -v "$tool" >/dev/null 2>&1 || { echo "Missing required tool: $tool" >&2; exit 1; }
done
make clean all check
echo "Build and Multiboot2 checks passed."
