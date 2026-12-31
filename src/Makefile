CC=gcc
CFLAGS=-std=gnu11 -O2 -Wall -Wextra -Wno-misleading-indentation -Wno-unused-parameter -Wno-missing-field-initializers -ffreestanding -fno-stack-protector -fno-pic -no-pie -fcf-protection=none -mno-red-zone -mgeneral-regs-only -fno-asynchronous-unwind-tables -fno-strict-aliasing -fno-tree-loop-distribute-patterns
OBJ=boot.o lib.o mem.o cpu.o smp.o acpi.o pci.o con.o input.o xhci.o usb2.o block.o store.o mir.o snap.o balloon.o clock.o move.o nas.o backup.o ova.o zip.o suspend.o stats.o syslog.o alarm.o fat.o ntfs.o svm.o vmx.o vm.o apic.o pcdev.o flash.o tpm.o e1000.o ahci.o crypto.o nic.o net.o ip6.o tls.o web.o page.o ui.o
BEAR=../build/bearssl
TPM=../build/tpm
kernvisor.elf: $(OBJ) link.ld $(BEAR)/libbearssl.a $(TPM)/libtpm.a
	ld -m elf_x86_64 -nostdlib -static -z max-page-size=4096 -z noexecstack -T link.ld -o $@ $(OBJ) $(TPM)/libtpm.a $(BEAR)/libbearssl.a
	grub-file --is-x86-multiboot2 $@
%.o: %.c kv.h
	$(CC) $(CFLAGS) -c $< -o $@
con.o: font.h
vm.o balloon.o pcdev.o flash.o net.o apic.o e1000.o ahci.o suspend.o tpm.o: vmdev.h
tpm.o: tpm/kvtpm.h
xhci.o usb2.o: usb.h
net.o ip6.o web.o tls.o move.o nas.o: net.h
tls.o ova.o: CFLAGS+=-U_FORTIFY_SOURCE -I$(BEAR)/inc
page.o: page.html
pcdev.o: guestacpi.h guestsmbios.h
guestacpi.h: ../guest/dsdt.asl ../guest/mkacpi.py
	python3 ../guest/mkacpi.py ../guest/dsdt.asl $@
guestsmbios.h: kv.h ../guest/mksmbios.py
	python3 ../guest/mksmbios.py kv.h $@
%.o: %.S
	$(CC) -c $< -o $@
clean:
	rm -f *.o kernvisor.elf
# BearSSL ohne Betriebssystem: Zufall und Uhr liefert der Kernel. SSE/AES-NI läuft nur außerhalb der VM-Zeitscheiben.
BSRC=$(wildcard $(BEAR)/src/*.c $(BEAR)/src/*/*.c)
BFLAGS=-std=gnu11 -O2 -U_FORTIFY_SOURCE -ffreestanding -fno-stack-protector -fno-pic -fcf-protection=none -mno-red-zone -fno-asynchronous-unwind-tables -I$(BEAR)/inc -I$(BEAR)/src -DBR_USE_URANDOM=0 -DBR_USE_UNIX_TIME=0 -DBR_RDRAND=0 -DBR_USE_GETENTROPY=0
$(BEAR)/libbearssl.a: $(BSRC:.c=.bo)
	rm -f $@; ar rcs $@ $^
%.bo: %.c
	$(CC) $(BFLAGS) -c $< -o $@
# TPM-Referenz der Trusted Computing Group, ebenfalls ohne Betriebssystem. Rechnen lässt sie BearSSL (tpm/math.c), -fwrapv: Sie schiebt vorzeichenbehaftete Zahlen
TSRC=$(filter-out $(wildcard $(TPM)/tpm/src/X509/*.c),$(wildcard $(TPM)/tpm/src/*.c $(TPM)/tpm/src/*/*.c $(TPM)/tpm/src/*/*/*.c)) $(wildcard $(TPM)/tpm/cryptolibs/TpmBigNum/*.c)
TINC=-Itpm -I. -I$(TPM)/tpm/include -I$(TPM)/tpm/include/public -I$(TPM)/tpm/include/public/prototypes -I$(TPM)/tpm/include/private -I$(TPM)/tpm/include/private/prototypes -I$(TPM)/tpm/include/platform_interface -I$(TPM)/tpm/cryptolibs/common/include -I$(TPM)/tpm/cryptolibs/TpmBigNum/include -I$(TPM)/Platform/include -Itpm/libc
TFLAGS=$(BFLAGS) -w -fwrapv -fno-strict-aliasing $(TINC) -DHASH_LIB=Bear -DSYM_LIB=Bear -DMATH_LIB=TpmBigNum -DBN_MATH_LIB=Bear -DDEBUG=0
$(TPM)/libtpm.a: $(TSRC:.c=.to) $(TPM)/kv_math.to $(TPM)/kv_plat.to $(TPM)/kv_box.to
	rm -f $@; ar rcs $@ $^
$(TPM)/kv_%.to: tpm/%.c tpm/kvtpm.h
	$(CC) $(TFLAGS) -c $< -o $@
%.to: %.c
	$(CC) $(TFLAGS) -c $< -o $@
