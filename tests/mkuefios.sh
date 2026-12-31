#!/bin/sh
# Baut aus der Test-ISO von mktestos.sh eine reine UEFI-Test-ISO. Sie legt eine EFI-Systempartition auf der VM-Platte an und startet danach von dort.
# Aufruf: mkuefios.sh <testos.iso> <Ziel.iso>
set -e
S=$(realpath "$1"); O=$(realpath "$2"); T=$(mktemp -d); mkdir -p $T/iso/boot/grub $T/r
for f in vmlinuz initrd; do xorriso -osirrox on -indev "$S" -extract /boot/$f $T/$f >/dev/null 2>&1; done
(cd $T/r && zcat ../initrd | cpio -id --quiet)
cat > $T/r/init <<'I'
#!/bin/sh
export PATH=/bin; mount -t proc p /proc; mount -t sysfs s /sys; mount -t devtmpfs d /dev; echo 1 >/proc/sys/kernel/printk
exec >/dev/tty1 2>&1 </dev/tty1
for D in /dev/vda /dev/sda; do [ -b $D ] && break; done
echo; [ -d /sys/firmware/efi ] && echo "UEFI AKTIV $(cat /sys/firmware/efi/fw_platform_size) BIT" || echo "KEIN UEFI"
echo "PROZESSOREN $(grep -c ^processor /proc/cpuinfo) SPEICHER $(($(grep MemTotal /proc/meminfo | tr -dc 0-9)/1024)) PLATTE $D UHR $(cat /sys/devices/system/clocksource/clocksource0/current_clocksource)"
dmesg | grep -i "acpi.*error\|firmware bug\|BUG:\|call trace\|soft lockup" | head -8
if grep -q vonplatte /proc/cmdline; then
  mount -t vfat -o iocharset=cp437 ${D}1 /mnt; N=$(cat /mnt/n 2>/dev/null || echo 0); N=$((N+1)); echo $N >/mnt/n; sync
  (cd /mnt && md5sum -c summe) && echo "SYSTEM VON FESTPLATTE START $N DATEN UNVERSEHRT"; umount /mnt; sync
  mount -t efivarfs e /sys/firmware/efi/efivars; cd /sys/firmware/efi/efivars; G=4b56aa61-93ca-11d2-aa0d-00e098032b8c
  printf "\\007\\000\\000\\000merker$N" > KVTest$N-$G && echo "GESPEICHERT $N"; echo "GEMERKT $(ls -d KVTest*-$G | wc -l) $(tail -c 7 KVTest1-$G)"; cd /
else
  insmod /isofs.ko; mount -t iso9660 -o ro /dev/sr0 /cd || echo CD FEHLT
  printf 'n\np\n1\n2048\n\nt\nef\nw\n' | fdisk $D >/dev/null 2>&1; sleep 1
  dd if=/cd/esp.img of=${D}1 bs=1M 2>/dev/null; sync; echo 3 >/proc/sys/vm/drop_caches; dd if=${D}1 bs=1M count=$(($(stat -c %s /cd/esp.img)/1048576)) 2>/dev/null | cmp - /cd/esp.img && echo "INSTALLATION FERTIG"
fi
while read -r z; do case $z in r) reboot -f;; o) poweroff -f;; *) sh -c "$z";; esac; done
I
chmod 755 $T/r/init; (cd $T/r && find . | cpio -o -H newc -R 0:0 --quiet | gzip -1) > $T/initrd
cp $T/vmlinuz $T/initrd $T/iso/boot/; dd if=/dev/urandom of=$T/daten bs=1M count=16 2>/dev/null; (cd $T && md5sum daten vmlinuz >summe)
c='menuentry t { linux VERZ/vmlinuz quiet ZUSATZ'
printf "set timeout=1\nterminal_output console\n$c\ninitrd VERZ/initrd\n}\n" | sed 's,VERZ,/boot,;s,ZUSATZ,,' > $T/iso/boot/grub/grub.cfg
printf "set timeout=1\nterminal_output console\n$c\ninitrd VERZ/initrd\n}\n" | sed 's,VERZ,($root),;s,ZUSATZ,vonplatte,' > $T/platte.cfg
printf 'search --file --set=root /platte.cfg\nconfigfile ($root)/platte.cfg\n' > $T/start.cfg
grub-mkstandalone -O x86_64-efi -o $T/bootx64.efi --modules="part_msdos fat normal linux search search_fs_file" "boot/grub/grub.cfg=$T/start.cfg" 2>/dev/null
truncate -s 96M $T/iso/esp.img; mkfs.vfat -F 32 $T/iso/esp.img >/dev/null; export MTOOLS_SKIP_CHECK=1; mmd -i $T/iso/esp.img ::EFI ::EFI/BOOT
mcopy -i $T/iso/esp.img $T/bootx64.efi ::EFI/BOOT/BOOTX64.EFI; for f in vmlinuz initrd daten summe platte.cfg; do mcopy -i $T/iso/esp.img $T/$f ::$f; done
grub-mkrescue -o "$O" $T/iso -- -volid KVUEFIOS >/dev/null 2>&1; rm -rf $T; ls -la "$O"
