#!/bin/sh
# Baut eine Test-ISO mit Original-Ubuntu-Kernel, die sich selbst auf Festplatte installiert (offline).
# Aufruf: mktestos.sh <entpacktes Kernelpaket> <Ziel.iso>
set -e
K=$1; O=$(realpath "$2"); T=$(mktemp -d); mkdir -p $T/r/bin $T/r/proc $T/r/sys $T/r/dev $T/r/mnt $T/r/cd $T/iso/boot/grub $T/r/etc
cp /bin/busybox $T/r/bin/; for a in $(/bin/busybox --list); do [ $a = busybox ] || ln -s busybox $T/r/bin/$a; done
find $K/ -name 'isofs.ko*' -exec cp {} $T/r/ \;; [ -f $T/r/isofs.ko.zst ] && zstd -dq --rm $T/r/isofs.ko.zst
cat > $T/r/init <<'I'
#!/bin/sh
export PATH=/bin; mount -t proc p /proc; mount -t sysfs s /sys; mount -t devtmpfs d /dev; echo 1 >/proc/sys/kernel/printk
exec >/dev/tty1 2>&1 </dev/tty1
if grep -q root=/dev/vda1 /proc/cmdline; then
  mount /dev/vda1 /mnt; N=$(cat /mnt/n 2>/dev/null || echo 0); N=$((N+1)); echo $N >/mnt/n; sync
  echo "SYSTEM VON FESTPLATTE, START $N"; (cd /mnt && md5sum -c summe) && echo "DATEN UNVERSEHRT"; umount /mnt
  exec sh
fi
insmod /isofs.ko; mount -t iso9660 -o ro /dev/sr0 /cd || { echo CD FEHLT; exec sh; }
echo "Installation von CD ..."; printf 'n\np\n1\n2048\n\na\n1\nw\n' | fdisk /dev/vda >/dev/null 2>&1; sleep 1; mke2fs /dev/vda1 >/dev/null; mount /dev/vda1 /mnt || exec sh
cp -r /cd/boot /cd/daten /mnt/; cp /cd/platte.cfg /mnt/boot/grub/grub.cfg; (cd /cd && md5sum daten boot/vmlinuz) >/mnt/summe
dd if=/cd/mbr.img of=/dev/vda bs=440 count=1 conv=notrunc 2>/dev/null; dd if=/cd/core.img of=/dev/vda bs=512 seek=1 conv=notrunc 2>/dev/null
umount /mnt; sync; echo "INSTALLATION FERTIG, Neustart"; sleep 2; busybox reboot -f
I
chmod 755 $T/r/init; (cd $T/r && find . | cpio -o -H newc -R 0:0 --quiet | gzip -1) > $T/iso/boot/initrd
cp $K/boot/vmlinuz-* $T/iso/boot/vmlinuz; dd if=/dev/urandom of=$T/iso/daten bs=1M count=24 2>/dev/null
c='menuentry t { linux /boot/vmlinuz vga=normal nomodeset quiet'
printf 'set timeout=1\nterminal_output console\n%s\ninitrd /boot/initrd\n}\n' "$c" > $T/iso/boot/grub/grub.cfg
printf 'set timeout=1\nterminal_output console\nset root=(hd0,msdos1)\n%s root=/dev/vda1\ninitrd /boot/initrd\n}\n' "$c" > $T/iso/platte.cfg
grub-mkimage -O i386-pc -p '(hd0,msdos1)/boot/grub' -o $T/iso/core.img biosdisk part_msdos ext2 normal linux configfile echo
python3 - $T/iso <<'P'
import struct,sys
d=sys.argv[1];c=bytearray(open(d+'/core.img','rb').read());struct.pack_into('<QHH',c,0x1F4,2,(len(c)+511)//512-1,0x820);open(d+'/core.img','wb').write(c)
m=bytearray(open('/usr/lib/grub/i386-pc/boot.img','rb').read());struct.pack_into('<Q',m,0x5C,1);m[0x66:0x68]=b'\x90\x90';open(d+'/mbr.img','wb').write(m)
P
grub-mkrescue -o $O $T/iso -- -volid KVTESTOS >/dev/null 2>&1; rm -rf $T; ls -la $O
