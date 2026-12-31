# Roadmap

**English** · [Deutsch](GEPLANT.md)

This list shows what is planned for KernVisor. The order is a suggestion; there are no fixed dates.

## Major projects

- [ ] **Step-by-step move to Rust:** The parts that process untrusted files and network data move first. The language thus protects where it helps most, and KernVisor stays usable throughout. [Proposals](docs/roadmap/rust.md)
- [ ] **Cluster operation:** If a host fails, its VMs restart automatically on another one. Important VMs store their data on several hosts at once, so that saved data survives. [Detailed concept](docs/roadmap/cluster.md)
- [ ] **Built-in firewall for hosts and VMs:** Simple rules define who can reach the host and which connections each VM may accept and open. The protection works outside the guest and cannot be turned off from there. [Proposals](docs/roadmap/firewall.md)
- [ ] **External storage over Fibre Channel and S3:** Backups are stored on S3, encrypted and protected against deletion. Running VMs use shared storage over iSCSI and Fibre Channel. [Detailed concept](docs/roadmap/storage.md)

## Important improvements

Details are under [Planned improvements](docs/roadmap/improvements.md).

**First: a reliable foundation**

- [ ] Try it on real hardware
- [ ] Run tests automatically on every change
- [ ] Test Windows and more Linux systems as guests
- [ ] Make different versions compatible with each other

**Next: security and data protection**

- [ ] Encrypt backups and transfer only changes
- [ ] Use free guest tools for Windows and Linux
- [ ] Sign updates and install them from the browser
- [ ] Sign-in with a second factor
- [ ] Shield VMs better against side-channel attacks

**Later: performance and scope**

- [ ] Handle devices of several VMs at the same time
- [ ] Support faster network cards
- [ ] VM disks on shared storage
- [ ] Documented interface for your own scripts
- [ ] Pass PCI devices through to VMs
