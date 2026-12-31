#!/bin/sh
# Baut das kleine Wurzelverzeichnis des Gastsystems
set -e
G=$(cd "$(dirname "$0")" && pwd); R=$(mktemp -d); O=$1
mkdir -p $R/bin $R/proc $R/sys $R/dev $R/tmp $R/root $R/etc
cp /bin/busybox $R/bin/busybox
for a in $(/bin/busybox --list); do case $a in busybox|poweroff|reboot|init) ;; *) ln -s busybox $R/bin/$a;; esac; done
cp $G/init $R/init; cp $G/poweroff $G/reboot $G/netz $R/bin/; chmod 755 $R/init $R/bin/netz $R/bin/poweroff $R/bin/reboot
gcc -Os -static -nostdlib -ffreestanding -fno-stack-protector -fno-pic -no-pie -fno-asynchronous-unwind-tables -fcf-protection=none -Wl,--build-id=none -s -o $R/bin/wachse $G/wachse.c
echo "root:x:0:0:root:/root:/bin/sh" > $R/etc/passwd; printf '%s\n' 'PS1="\u@\h:\w# "' 'alias poweroff=/bin/poweroff reboot=/bin/reboot halt=/bin/poweroff' > $R/etc/profile
(cd $R && find . | LC_ALL=C sort | cpio -o -H newc -R 0:0 --quiet | gzip -9n) > $O
rm -rf $R
