#!/bin/sh
# Baut aus der Test-ISO von mkuefios.sh eine für TPM und Secure Boot: Startkette mit Signatur (shim, GRUB und Kernel von Ubuntu) und tpm2-tools im Startabbild.
# Aufruf: mktpmos.sh <uefios.iso> <Ordner mit entpackten Paketen shim-signed und grub-efi-amd64-signed> <Ziel.iso>
set -e
S=$(realpath "$1"); G=$(realpath "$2"); O=$(realpath "$3"); T=$(mktemp -d); mkdir -p $T/iso $T/r
xorriso -osirrox on -indev "$S" -extract / $T/iso >/dev/null 2>&1; chmod -R u+w $T/iso
(cd $T/r && zcat ../iso/boot/initrd | cpio -id --quiet); mkdir -p $T/r/lib64 $T/r/lib $T/r/tmp
cp "$(command -v tpm2)" $T/r/bin/; for a in startup getcap pcrread pcrextend createprimary create load unseal sign verifysignature flushcontext nvdefine nvincrement nvread createek createak quote checkquote eventlog getrandom policypcr createpolicy readpublic evictcontrol hash clear selftest shutdown; do ln -sf tpm2 $T/r/bin/tpm2_$a; done
D=$(ls /usr/lib/x86_64-linux-gnu/libtss2-tcti-device.so.0)
for f in $(ldd "$(command -v tpm2)" $D | grep -o '/[^ :]*\.so[^ :]*' | sort -u) $D; do cp -L $f $T/r/lib/; done; cp -L /lib64/ld-linux-x86-64.so.2 $T/r/lib64/; ln -sf libtss2-tcti-device.so.0 $T/r/lib/libtss2-tcti-device.so
gcc -O1 -static -o $T/r/bin/nvangriff "$(dirname "$0")/nvangriff.c"
cat > $T/r/init <<'I'
#!/bin/sh
export PATH=/bin LD_LIBRARY_PATH=/lib TPM2TOOLS_TCTI=device:/dev/tpmrm0; mount -t proc p /proc; mount -t sysfs s /sys; mount -t devtmpfs d /dev; mount -t securityfs s /sys/kernel/security; echo 1 >/proc/sys/kernel/printk
exec >/dev/tty1 2>&1 </dev/tty1; cd /tmp
for D in /dev/vda /dev/sda; do [ -b $D ] && break; done
X=/tmp/fehler; ok() { if "$@" >/tmp/aus 2>$X; then return 0; else echo "NICHT GELUNGEN $1 $2"; tail -n 3 $X | cut -c1-150; return 1; fi; }
f() { tpm2_flushcontext -t; tpm2_flushcontext -l; } >/dev/null 2>&1
pcr() { tpm2_pcrread sha256:$1 2>/dev/null | grep -o '0x[0-9A-F]*' | cut -c3-; }
echo; if ls /sys/class/tpm/tpm0 >/dev/null 2>&1; then echo "TPM $(cat /sys/class/tpm/tpm0/tpm_version_major) PROZESSOREN $(grep -c ^processor /proc/cpuinfo)"; else echo "KEIN TPM"; fi
mount -t efivarfs e /sys/firmware/efi/efivars; echo "SECURE BOOT $(tail -c 1 /sys/firmware/efi/efivars/SecureBoot-* | od -An -tu1 | tr -d ' ')"
dmesg | grep -i "tpm.*\(err\|fail\|timed\)\|acpi.*error\|firmware bug\|BUG:\|call trace\|soft lockup" | head -8
last() {                                            # Dauerlast: jede Runde verlängert PCR 16 und vergleicht mit der eigenen Rechnung
  W=$(pcr 16); I=0; ok tpm2_createprimary -C n -G ecc256 -c l.ctx -a 'fixedtpm|fixedparent|sensitivedataorigin|userwithauth|sign' || return; f; echo a >l
  while :; do I=$((I+1)); H=$(echo $I | sha256sum | cut -d' ' -f1)
    ok tpm2_pcrextend 16:sha256=$H || break; W=$(printf %s "$W$H" | xxd -r -p | sha256sum | cut -d' ' -f1 | tr a-f A-F); [ "$W" = "$(pcr 16)" ] || { echo "PCR FALSCH IN RUNDE $I"; break; }
    ok tpm2_sign -c l.ctx -o l.sig l || break; f; ok tpm2_nvincrement 0x1500020 -C o || break; [ $((I%5)) = 0 ] && echo "RUNDE $I GUT ZAEHLER $(tpm2_nvread 0x1500020 -C o 2>/dev/null | xxd -p | tr -d '\n' | tail -c 6)"; done; }
if grep -q vonplatte /proc/cmdline; then
  mount -t vfat -o iocharset=cp437 ${D}1 /mnt; N=$(cat /mnt/n 2>/dev/null || echo 0); N=$((N+1)); echo $N >/mnt/n; sync; echo "START $N"
  if [ -c /dev/tpmrm0 ]; then
    # Messungen der Firmware nachrechnen: Protokoll und PCR müssen zusammenpassen
    tpm2_eventlog /sys/kernel/security/tpm0/binary_bios_measurements >log 2>$X; sed -n '/^pcrs:/,$p' log | sed -n '/sha256:/,$p' | grep -o '^ *[0-9]* *: 0x[0-9a-f]*' | tr a-f A-F | tr -d ' ' | sed 's/0X/0x/' >soll
    G=0; B=0; while IFS=: read -r p w; do [ "0x$(pcr $p)" = "$w" ] && G=$((G+1)) || { B=$((B+1)); echo "PCR $p WEICHT AB"; }; done <soll; echo "PCR GEPRUEFT $G ABWEICHUNG $B"
    if [ ! -f /mnt/s.pub ]; then
      tpm2_pcrread sha256:7 -o p7 >/dev/null; ok tpm2_createprimary -C o -G ecc256 -c p.ctx; f; ok tpm2_createpolicy --policy-pcr -l sha256:7 -L pol; echo "geheim wort" >s
      ok tpm2_create -C p.ctx -L pol -i s -u /mnt/s.pub -r /mnt/s.priv; f; ok tpm2_nvdefine 0x1500020 -C o -a 'nt=1|ownerread|ownerwrite'; ok tpm2_createek -c 0x81010001 -G rsa -u /mnt/ek.pub; f; sync; echo "VERSIEGELT"
    fi
    ok tpm2_nvincrement 0x1500020 -C o; echo "ZAEHLER $(tpm2_nvread 0x1500020 -C o 2>/dev/null | xxd -p | tr -d '\n' | tail -c 6)"
    ok tpm2_createprimary -C o -G ecc256 -c p.ctx; f; if ok tpm2_load -C p.ctx -u /mnt/s.pub -r /mnt/s.priv -c s.ctx; then f; tpm2_unseal -c s.ctx -p pcr:sha256:7 >o 2>$X && echo "SIEGEL OFFEN: $(cat o)" || echo "SIEGEL BLEIBT ZU"; fi; f
    tpm2_readpublic -c 0x81010001 -o ek2 >/dev/null 2>&1 && cmp -s ek2 /mnt/ek.pub && echo "IDENTITAET GLEICH" || echo "IDENTITAET ANDERS"
    ok tpm2_createak -C 0x81010001 -c ak.ctx -G ecc -g sha256 -s ecdsa -u ak.pem -f pem -n ak.name && f; ok tpm2_quote -c ak.ctx -l sha256:0,4,7 -q abcd -m q.msg -s q.sig -o q.pcr -g sha256 && f; ok tpm2_checkquote -u ak.pem -m q.msg -s q.sig -f q.pcr -g sha256 -q abcd && echo "BEGLAUBIGUNG GUT"
  fi
  umount /mnt; sync; echo "BEREIT $N"
else
  insmod /isofs.ko; mount -t iso9660 -o ro /dev/sr0 /cd || echo CD FEHLT
  printf 'n\np\n1\n2048\n\nt\nef\nw\n' | fdisk $D >/dev/null 2>&1; sleep 1
  dd if=/cd/esp.img of=${D}1 bs=1M 2>/dev/null; sync; echo "INSTALLATION FERTIG"
fi
while read -r z; do case $z in r) reboot -f;; o) poweroff -f;; l) last & ;; k) (time -p tpm2_createprimary -C o -G rsa2048 -c /tmp/k.ctx) 2>&1 | grep real; echo "SCHLUESSEL FERTIG";;
  u|m) [ $z = u ] && S=ohne || S=mit; mount -t vfat -o iocharset=cp437 ${D}1 /mnt && cp /mnt/$S.efi /mnt/EFI/BOOT/BOOTX64.EFI && umount /mnt && sync && echo "STARTDATEI $S SIGNATUR";; g|h) [ $z = g ] && S=ohne.efi || S=grub.efi; mount -t vfat -o iocharset=cp437 ${D}1 /mnt && cp /mnt/$S /mnt/EFI/BOOT/grubx64.efi && umount /mnt && sync && echo "ZWEITE STUFE $S";;
  a|c|d|e|x) nvangriff $z;; v) V=/sys/firmware/efi/efivars; W=11111111-2222-3333-4444-555555555555; echo "SCHLUESSEL $(cat $V/PK-* $V/KEK-* $V/db-* 2>/dev/null | sha256sum | cut -c1-8) DBX $(cat $V/dbx-* 2>/dev/null | wc -c) GUT $(tail -c +5 $V/KvGut-$W 2>/dev/null) WEG $(ls $V | grep -c KvWeg)"; nvangriff l | tr ' ' '\n' | grep -c "KvBoese\|MokSBState" | sed 's/^/FREMDE VARIABLEN /';;
  b) V=/sys/firmware/efi/efivars; W=11111111-2222-3333-4444-555555555555; for x in KvGut:erste KvWeg:weg; do n=$V/${x%%:*}-$W; { printf '\007\0\0\0'; printf ${x##*:}; } >/tmp/x; cat /tmp/x >$n; done; sleep 1; nvangriff i $V/KvGut-$W $V/KvWeg-$W; { printf '\007\0\0\0'; printf zweite; } >/tmp/x; cat /tmp/x >$V/KvGut-$W; rm $V/KvWeg-$W && echo "VARIABLEN ANGELEGT $(tail -c +5 $V/KvGut-$W)";; *) sh -c "$z";; esac; done
I
chmod 755 $T/r/init; (cd $T/r && find . | cpio -o -H newc -R 0:0 --quiet | gzip -1) > $T/initrd; cp $T/initrd $T/iso/boot/initrd
export MTOOLS_SKIP_CHECK=1; E=$T/iso/esp.img; rm -f $E; truncate -s 160M $E; mkfs.vfat -F 32 $E >/dev/null; mmd -i $E ::EFI ::EFI/BOOT ::EFI/ubuntu
mcopy -i $E $G/usr/lib/shim/shimx64.efi.signed.latest ::EFI/BOOT/BOOTX64.EFI; mcopy -i $E $G/usr/lib/grub/x86_64-efi-signed/grubx64.efi.signed ::EFI/BOOT/grubx64.efi
printf 'set timeout=1\nsearch --file --set=root /vmlinuz\nmenuentry t {\nlinux /vmlinuz quiet vonplatte\ninitrd /initrd\n}\n' >$T/grub.cfg; mcopy -i $E $T/grub.cfg ::EFI/ubuntu/grub.cfg
printf 'search --file --set=root /EFI/ubuntu/grub.cfg\nconfigfile ($root)/EFI/ubuntu/grub.cfg\n' > $T/start.cfg
grub-mkstandalone -O x86_64-efi -o $T/ohne.efi --modules="part_msdos fat normal linux search search_fs_file" "boot/grub/grub.cfg=$T/start.cfg" 2>/dev/null
mcopy -i $E $T/ohne.efi ::ohne.efi; mcopy -i $E $G/usr/lib/shim/shimx64.efi.signed.latest ::mit.efi; mcopy -i $E $G/usr/lib/grub/x86_64-efi-signed/grubx64.efi.signed ::grub.efi; mcopy -i $E $T/iso/boot/vmlinuz ::vmlinuz; mcopy -i $E $T/initrd ::initrd
grub-mkrescue -o "$O" $T/iso -- -volid KVTPMOS >/dev/null 2>&1; rm -rf $T; ls -la "$O"
