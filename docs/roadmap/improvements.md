# Planned improvements

**English** · [Deutsch](../geplant/verbesserungen.md)

**Status:** Proposals based on version 0.67. They complement the major projects [Rust](rust.md), [cluster](cluster.md) and [firewall](firewall.md).

## First: a reliable foundation

### Try it on real hardware

- **Today:** tested in the emulators QEMU and Bochs.
- **Goal:** a list of computers, network cards and disks on which KernVisor demonstrably works.
- **First step:** start “try without installing” on a spare PC and save the log.
- **Important for:** everything else, especially automatic restart in the cluster.

### Run tests automatically on every change

- **Today:** The tests are run by hand on the development computer.
- **Goal:** GitHub builds every change and runs quick tests; the full test run follows before each release.
- **First step:** set up the build and the tests that need no emulator, for example `zip_test.py`.
- **Important for:** Rust, because old and new modules are constantly compared this way.

### Test Windows and more Linux systems as guests

- **Today:** Ubuntu 20.04 has been tested. Devices, TPM and Secure Boot are prepared for Windows.
- **Goal:** tested installations of Windows 11, a current Ubuntu, Debian and Fedora.
- **First step:** begin with current Ubuntu and Debian, then Windows with AHCI/SATA and UEFI.

### Make different versions compatible with each other

- **Today:** Suspended VMs and live migration need the same version on both sides.
- **Goal:** The saved state carries a format number, and neighboring versions understand each other.
- **First step:** describe the format and add a test with the respective previous version.
- **Important for:** the cluster, so that hosts can be updated one after another without downtime.

## Next: security and data protection

### Encrypt backups and transfer only changes

- **Today:** Every backup is complete and unencrypted, as is the transfer to network storage.
- **Goal:** After one full backup, only changed blocks follow, encrypted if you wish.
- **First step:** save the list of changed blocks so that it survives a restart.
- **Important for:** the cluster, because the periodic copy needs the same list.

### Use free guest tools for Windows and Linux

- **Today:** KernVisor shuts down VMs via ACPI and shows the host name and IPv4 address without any additional program. A backup taken while the VM is running starts as if after a power failure.
- **Goal:** the free [QEMU Guest Agent](https://pve.proxmox.com/wiki/Qemu-guest-agent) briefly freezes the guest for backups and snapshots, so that everything is on the disk beforehand. On Windows this uses the built-in VSS service.
- **First step:** build the communication channel to the VM (virtio-serial) and the control in the host, test with Linux first.
- **Security:** the agent stays optional and receives only the commands it needs. If it does not respond, the backup continues as before after a short time.
- **Windows:** drivers and agent are freely available on the [virtio-win ISO](https://github.com/virtio-win/virtio-win-pkg-scripts). Windows itself must be tested as a guest first.

### Sign updates and install them from the browser

- **Today:** Updates run from the installation medium. A checksum shows whether the download is complete.
- **Goal:** The host checks the signature before accepting a new version and returns to the previous one if it has trouble starting.
- **First step:** sign releases. The secret key stays outside the repository.

### Sign-in with a second factor

- **Today:** sign-in with name and password.
- **Goal:** additionally a one-time code from an app (TOTP), selectable per account, with backup codes.
- **First step:** build the method including a check of the clock. Access directly on the host remains as a way back in.

### Shield VMs better against side-channel attacks

- **Today:** The isolation of VMs is not hardened against them.
- **Goal:** use the processor's known protective measures when switching between VMs and, if you wish, never run two VMs on the same core.
- **First step:** show which vulnerabilities and protective features the processor reports.

## Later: performance and scope

### Handle devices of several VMs at the same time

- **Today:** Access to virtual devices is always handled by one core at a time.
- **Goal:** a lock per VM instead of one for all.
- **First step:** measure how much time VMs spend waiting.

### Support faster network cards

- **Today:** cards from Intel and Realtek with 1 Gbit/s, plus Intel with 2.5 Gbit/s.
- **Goal:** Realtek 8125 and a common 10 Gbit card.
- **Important for:** the cluster, because the synchronous mirror needs a fast network.

### VM disks on shared storage

- **Today:** VMs are stored on the host's disks; the NAS is used for backups.
- **Goal:** run VMs directly from network storage, via iSCSI, Fibre Channel or NFS. Details are in the [storage concept](storage.md).
- **Important for:** the cluster, where it is one of the three options.

### Documented interface for your own scripts

- **Today:** The web interface uses an internal interface that can change at any time.
- **Goal:** documented, stable commands and separate access keys with limited rights.

### Pass PCI devices through to VMs

- **Today:** VMs only see emulated devices.
- **Goal:** assign a network or graphics card permanently to one VM.
- **Requirement:** real hardware for testing and support for the computer's memory isolation (IOMMU).

## What belongs together

| Improvement | helps Rust | helps the cluster |
|---|---|---|
| Automatic tests | ✓ | ✓ |
| Compatible versions | | ✓ |
| List of changed blocks | | ✓ |
| Faster network cards | | ✓ |
| Shared storage | | ✓ |
