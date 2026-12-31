# Lizenzhinweise

Der eigene Code von KernVisor steht unter der [MIT-Lizenz](LICENSE).

Für diese Dateien im Repository gelten die Lizenzen ihrer Herkunft:

| Dateien | Herkunft | Lizenz |
|---|---|---|
| `src/tpm/TpmConfiguration/`, `src/tpm/referenz.patch` | [TPM-2.0-Referenz](https://github.com/microsoft/ms-tpm-20-ref) der Trusted Computing Group und von Microsoft | BSD, siehe [`src/tpm/LICENSE-TPM-Referenz.txt`](src/tpm/LICENSE-TPM-Referenz.txt) |
| `src/font.h` | Bildschirmschrift Terminus | [SIL OFL 1.1](https://openfontlicense.org) |
| Änderungen an der UEFI-Firmware (`uefi.patch`, `guest/uefi.patch`) | [EDK II](https://github.com/tianocore/edk2) | BSD-2-Clause-Patent |
| Änderungen an QEMU (`tests/*.patch`) | [QEMU](https://www.qemu.org) | GPL-2.0 |

Die fertige ISO enthält weitere fremde Bestandteile, zum Beispiel Linux, BusyBox, GRUB, SeaBIOS, OVMF und BearSSL. Sie sind im [README](README.md#fremde-bestandteile-auf-der-iso) aufgeführt und behalten ihre eigenen Lizenzen.
