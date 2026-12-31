# Lizenzhinweise

Der eigene Code von KernVisor steht unter der [MIT-Lizenz](LICENSE).

Für diese Dateien im Repository gelten die Lizenzen ihrer Herkunft:

| Dateien | Herkunft | Lizenz |
|---|---|---|
| `src/tpm/TpmConfiguration/`, `src/tpm/referenz.patch` | [TPM-2.0-Referenz](https://github.com/microsoft/ms-tpm-20-ref) der Trusted Computing Group und von Microsoft | BSD, siehe [`src/tpm/LICENSE-TPM-Referenz.txt`](src/tpm/LICENSE-TPM-Referenz.txt) |
| `src/font.h` | Bildschirmschrift Terminus | [SIL OFL 1.1](https://openfontlicense.org) |
| Änderungen an der UEFI-Firmware (`uefi.patch`, `guest/uefi.patch`) | [EDK II](https://github.com/tianocore/edk2) | BSD-2-Clause-Patent |
| Änderungen an QEMU (`tests/*.patch`) | [QEMU](https://www.qemu.org) | GPL-2.0 |

## Fremde Bestandteile auf der ISO

Diese Programme liegen fertig übersetzt auf der ISO und behalten ihre eigenen Lizenzen:

| Bestandteil | Lizenz | Quellcode |
|---|---|---|
| Linux 6.8.12 (Gastsystem) | [GPL-2.0](LIZENZEN/GPL-2.0.txt) | [Ubuntu-Quellpaket `linux`](https://launchpad.net/ubuntu/noble/+source/linux), Konfiguration in `guest/linux.config` |
| BusyBox 1.36.1 | [GPL-2.0](LIZENZEN/GPL-2.0.txt) | [Ubuntu-Quellpaket `busybox`](https://launchpad.net/ubuntu/noble/+source/busybox) |
| GRUB 2.12 | [GPL-3.0](LIZENZEN/GPL-3.0.txt) | [Ubuntu-Quellpaket `grub2`](https://launchpad.net/ubuntu/noble/+source/grub2) |
| SeaBIOS 1.16.3 | [LGPL-3.0](LIZENZEN/LGPL-3.0.txt) | [seabios, `rel-1.16.3`](https://github.com/coreboot/seabios/tree/rel-1.16.3), Einstellungen in `build.sh` |
| OVMF aus EDK II | BSD-2-Clause-Patent und weitere, Text auf der ISO | [Ubuntu-Quellpaket `edk2`](https://launchpad.net/ubuntu/noble/+source/edk2) mit `guest/uefi.patch` |
| BearSSL 0.6 | MIT, Text auf der ISO | [bearssl.org](https://bearssl.org) |
| TPM-2.0-Referenz | BSD, Text auf der ISO | [ms-tpm-20-ref](https://github.com/microsoft/ms-tpm-20-ref) mit `src/tpm/referenz.patch` |

`build.sh` baut die ISO aus diesen Quellen.
