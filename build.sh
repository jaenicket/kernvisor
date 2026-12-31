#!/bin/sh
# Baut KernVisor vollständig. Voraussetzungen siehe README.md
set -e
cd "$(dirname "$0")"; mkdir -p build
if [ ! -d build/bearssl ]; then                   # TLS-Bibliothek BearSSL 0.6, geprüft über ihre SHA-256-Summe
  T=build/bearssl.tar.xz; curl -sSfL -o $T "https://archive.ubuntu.com/ubuntu/pool/universe/b/bearssl/bearssl_0.6+dfsg.1.orig.tar.xz"
  echo "102a625bd8f6155260867a50c508df8d8c3f796985dd744df1a68e5cd1a79004  $T" | sha256sum -c --quiet
  mkdir build/bearssl.neu; tar xJf $T -C build/bearssl.neu --strip 1; mv build/bearssl.neu build/bearssl
fi
if [ ! -d build/tpm ]; then                       # TPM-Referenz der Trusted Computing Group mit den Korrekturen aus src/tpm/referenz.patch
  C=ee21db0a941decd3cac67925ea3310873af60ab3; rm -rf build/tpm.neu; mkdir build/tpm.neu
  curl -sSfL "https://codeload.github.com/microsoft/ms-tpm-20-ref/tar.gz/$C" | tar xz -C build/tpm.neu --strip 1
  (cd build/tpm.neu; find LICENSE TPMCmd/tpm TPMCmd/Platform/include -type f | LC_ALL=C sort | xargs sha256sum | sha256sum) | grep -q 393e14e923c6f03fe549993afab5b0caa36a1bf41f8fcfb0100b49eeb43894b9 || { echo "Die TPM-Referenz hat einen unerwarteten Inhalt."; exit 1; }
  patch -s -p1 -d build/tpm.neu/TPMCmd/tpm <src/tpm/referenz.patch; mv build/tpm.neu/LICENSE build/tpm.neu/TPMCmd/; mv build/tpm.neu/TPMCmd build/tpm; rm -rf build/tpm.neu
fi
make -C src -j"$(nproc)"
if [ ! -f build/guest-kernel ]; then
  [ -d build/linux-source-6.8.0 ] || tar xjf /usr/src/linux-source-6.8.0/linux-source-6.8.0.tar.bz2 -C build
  cd build/linux-source-6.8.0; make -s tinyconfig; ./scripts/kconfig/merge_config.sh -m .config ../../guest/linux.config >/dev/null; make -s olddefconfig; make -s -j"$(nproc)" bzImage; cd ../..
  cp build/linux-source-6.8.0/arch/x86/boot/bzImage build/guest-kernel
fi
if [ ! -f build/guest-bios ]; then
  # Gast-Firmware SeaBIOS 1.16.3 und zugehöriges VGA-BIOS
  [ -d build/seabios ] || { mkdir -p build/seabios; curl -sSfL https://codeload.github.com/coreboot/seabios/tar.gz/refs/tags/rel-1.16.3 | tar xz -C build/seabios --strip 1; }
  cd build/seabios
  for o in QEMU=y QEMU_HARDWARE=y ACPI=n MPTABLE=n TCGBIOS=n XEN=n USB=n NVME=n AHCI=y SDCARD=n FLOPPY=n LPT=n VMWPORT=n ROM_SIZE=128; do echo CONFIG_$o; done > .config
  make olddefconfig >/dev/null; make EXTRAVERSION=-kernvisor >/dev/null; cp out/bios.bin ../guest-bios; make clean >/dev/null
  for o in BUILD_VGABIOS=y VGA_BOCHS=y VGA_BOCHS_STDVGA=y; do echo CONFIG_$o; done > .config
  make olddefconfig >/dev/null; make EXTRAVERSION=-kernvisor out/vgabios.bin >/dev/null; cp out/vgabios.bin ../guest-vgabios; cd ../..
fi
if [ ! -f build/guest-uefi ]; then
  # UEFI-Firmware OVMF aus dem Ubuntu-Quellpaket edk2 2024.02-2ubuntu0.10, gebaut mit TPM und Secure Boot, geprüft über SHA-256-Summen
  E=build/edk2; rm -rf $E; mkdir $E; U=https://archive.ubuntu.com/ubuntu/pool/main/e/edk2
  for f in orig:3986e42620845cf799ed2cc863fe97603a433e64842e335fe8f4746d9b3b5b21 2ubuntu0.10.debian:590bbf0244e81e689ce325304c45fe20ac2d5ad9682470e3bc84352e2b1970fd; do
    n=edk2_2024.02$([ "${f%%:*}" = orig ] && echo . || echo -)${f%%:*}.tar.xz; [ -f build/$n ] || curl -sSfL -o build/$n $U/$n; echo "${f##*:}  build/$n" | sha256sum -c --quiet; tar xJf build/$n -C $E; done
  D=$(cd $E/edk2-*/ && pwd); for p in $(sed 's/#.*//' $E/debian/patches/series); do patch -s -p1 -d "$D" <$E/debian/patches/"$p"; done
  patch -s -p1 -d "$D" <guest/uefi.patch      # sperrt die Einstellungen, bevor das Betriebssystem übernimmt, siehe src/flash.c
  bash guest/mkuefi.sh "$D"; cp "$D"/Build/OvmfX64/RELEASE_GCC5/FV/OVMF.fd build/guest-uefi; cp $E/debian/copyright build/guest-uefi-lizenz.txt
fi
if [ ! -f build/guest-sbkeys ]; then               # Schlüssel von Microsoft für Secure Boot aus dem Ubuntu-Paket ovmf
  H=a9b2b13aba3d4629593913471af7545bd8eef1d414f33cab4c86fff7d5bc09b9; V=/usr/share/OVMF/OVMF_VARS_4M.ms.fd
  if ! echo "$H  $V" | sha256sum -c --status 2>/dev/null; then
    curl -sSfL -o build/ovmf.deb https://launchpad.net/ubuntu/+archive/primary/+files/ovmf_2024.02-2ubuntu0.10_all.deb
    dpkg-deb -x build/ovmf.deb build/ovmf; V=build/ovmf$V; echo "$H  $V" | sha256sum -c --quiet
  fi
  python3 guest/mksbkeys.py $V build/guest-sbkeys
fi
sh guest/mkinitrd.sh build/guest-initrd
python3 mkimage.py "$@"
