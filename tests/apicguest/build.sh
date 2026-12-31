#!/bin/sh
# Aufruf: build.sh <Ziel.iso>
set -e; cd "$(dirname "$0")"; T=$(mktemp -d); mkdir -p $T/i/boot/grub
gcc -O1 -ffreestanding -fno-stack-protector -fno-pic -no-pie -fcf-protection=none -mno-red-zone -mno-sse -mno-mmx -nostdlib -Wl,-Ttext=0x101000,--section-start=.mb=0x100000,-z,max-page-size=4096,--build-id=none -o $T/i/boot/t.elf boot.S main.c
printf 'set timeout=0\nterminal_output console\nmenuentry t { multiboot2 /boot/t.elf\n}\n' > $T/i/boot/grub/grub.cfg
grub-mkrescue -d /usr/lib/grub/i386-pc -o "$1" $T/i -- -volid APICTEST >/dev/null 2>&1; rm -rf $T; ls -la "$1"
