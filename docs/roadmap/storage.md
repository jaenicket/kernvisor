# External storage over Fibre Channel and S3: concept

**English** · [Deutsch](../geplant/speicher.md)

**Status:** draft of 31 December 2026, none of this is implemented yet. All sizes and times are proposed starting values.

## In short

Fibre Channel and S3 solve two different tasks:

| | Fibre Channel (FC) | S3 |
|---|---|---|
| What it is | a separate, fast network to a storage system | storage for files over HTTPS, in the cloud or on your own premises |
| What it suits | **running VMs** | **backups**, ISOs and templates |
| Hardware needed | FC card, usually a switch, storage system | none, the network is enough |
| Benefit in a cluster | all hosts reach the same disks | off-site copy for emergencies |

**Recommended order:**

1. **Backups to S3.** This brings the greatest protection against data loss and needs no new hardware.
2. **iSCSI** as the basis for shared storage. It uses the same storage commands as FC, but runs over the existing network and can be tested in the emulator.
3. **Fibre Channel** with one card family, as soon as hardware for testing is available.
4. **NVMe over TCP** later, as a fast path over ordinary networks.

```mermaid
flowchart LR
  V["Running VMs"] --> L["Local disks<br>available today"]
  V --> G["Shared layer<br>several paths, locks"]
  G --> I["iSCSI"]
  G --> F["Fibre Channel"]
  G -.-> N["NVMe over TCP"]
  S["Backups"] --> A["NAS over NFS<br>available today"]
  S --> O["S3"]
```

## Usable right away: an intermediary

If you already have an FC storage system, you can use it for backups by a detour. A small Linux server with an FC card mounts the storage and passes it on over NFS. KernVisor backs up to it as to any other NAS. We have not tried this setup yet.

## What other solutions show

| Solution | Method | What KernVisor adopts |
|---|---|---|
| **Proxmox VE** | Storage over iSCSI, FC and NVMe is [treated the same and divided into virtual disks with LVM](https://pve.proxmox.com/pve-docs/chapter-pvesm.html). Locks apply across the whole cluster. | one shared layer for all connections, locks in the cluster |
| **VMware VMFS** | Every host writes [a sign of life every 3 seconds](https://knowledge.broadcom.com/external/article/330024/vmfs-heartbeat-and-usage-of-ats.html) to the shared storage. An atomic compare-and-write command keeps delayed writes from overwriting newer ones. | the same command protects the management data |
| **VMware when all paths fail** | [I/O of the VMs keeps being retried](https://docs.vmware.com/en/VMware-vSphere/8.0/vsphere-storage/GUID-75214ECC-DC3B-4C06-95D4-221A8C03B94A.html), everything else has a limit of 140 seconds. | pause the VM instead of reporting errors |
| **FreeBSD** | The `isp` driver supports [QLogic cards from 4 to 64 Gbit/s](https://src.rcs.uwaterloo.ca/raw/freebsd-src/share/man/man4/isp.4) and uses a BSD licence. | a model for the FC driver, the licence is compatible with KernVisor's MIT licence |
| **Proxmox Backup Server** | Backups to S3 with [a dedicated local cache, 64 to 128 GiB recommended](https://lists.proxmox.com/pipermail/pbs-devel/2025-July/014331.html). [Only one running installation](https://lists.proxmox.com/pipermail/pbs-devel/2025-July/014062.html) may use a storage area. | a separate area per host, HTTPS required |
| **LSVD** (research) | Virtual disks on S3 with [a fast SSD as a cache](https://rs3lab.github.io/assets/papers/2022/hajkazemi-aschenbrenner:lsvd.pdf). If the SSD is lost, confirmed data is missing too. | the reason why running VMs should not be on S3 |

## Part 1: backups to S3

### Process

1. The backup is **encrypted before it is sent**. The provider sees only unreadable data.
2. It travels in parts. S3 allows [up to 10,000 parts of at least 5 MiB](https://docs.amazonaws.cn/en_us/AmazonS3/latest/userguide/qfacts.html), so the part size grows with the disk.
3. Every part carries a checksum. At Amazon, [S3 recalculates it and rejects damaged data](https://docs.aws.amazon.com/AmazonS3/latest/userguide/checking-object-integrity-upload.md).
4. If the connection drops, the upload continues after the last finished part.
5. The backup becomes visible only once all parts have arrived. Half backups therefore never appear in the list.
6. A [condition on the write](https://docs.aws.amazon.com/AmazonS3/latest/userguide/conditional-writes.html) prevents two hosts from overwriting the same backup.
7. Older backups are removed only when the new one is complete, as with the NAS today.

### Protection against deletion and ransomware

S3 can lock files for a fixed time ([Object Lock](https://docs.aws.amazon.com/AmazonS3/latest/userguide/object-lock.md)). In the strict setting no user can delete them before that, not even the account owner. Even someone who takes over KernVisor cannot touch these backups.

- **Recommendation:** lock for 14 to 30 days. The mild setting is suited to trying it out.
- **Credentials:** a separate key for this storage area only, without the right to lift locks.
- **Note:** locked backups cost storage space until they expire.

### The key

Without the key no backup can be restored. KernVisor therefore shows it once during setup and asks for confirmation that it is kept **outside the host**. A trial restore verifies this.

### Later: transfer changes only

In the second step a backup consists of small pieces and a table of contents. Identical pieces are stored only once. This saves a lot of transfer but demands more care: a piece may disappear only when no backup needs it any more, and its lock must last as long as that of the newest backup.

### Which S3 storage fits?

S3 is now the name of a widely used interface. Not every provider can do everything, so KernVisor checks during setup what is available.

| Location | Examples | Note |
|---|---|---|
| Cloud | Amazon S3 and compatible providers | check the cost of storage, requests and retrieval beforehand |
| On premises | [Ceph, Garage](https://lwn.net/Articles/1077739/) | Ceph is extensive, Garage is small. According to this comparison Garage has no versioning, which also rules out a lock modelled on Amazon's |
| On premises | MinIO | no longer recommended for new setups, the open project was [archived in February 2026](https://lwn.net/Articles/1077739/) |

At least one backup should be off-site. S3 on the same device as the NAS does not protect against fire or theft.

### Why running VMs do not belong on S3

A VM constantly writes small amounts and waits for every confirmation. S3 is made for large, finished files. A fast cache helps, but as long as data exists only there, it is lost together with the cache. That contradicts the goal of losing as little as possible.

## Part 2: shared storage over iSCSI and Fibre Channel

### One layer for all connections

FC and iSCSI carry the same storage commands (SCSI). Everything they have in common is therefore built only once:

| Building block | Purpose |
|---|---|
| **Several paths** | If a cable, card or switch fails, access continues over the second path |
| **Unique identifier** | The host recognizes the same storage on all paths as a single one |
| **Reservation** | The storage itself turns away hosts without permission |
| **Many requests at once** | Today KernVisor handles requests one after the other. With remote storage that would slow things down |
| **Durable storage** | A flush from the VM reaches the storage system |
| **Release** | The host returns deleted areas to the storage system |

### Protection against double writes

Two hosts writing to the same storage without rules destroy the data. Sharing therefore grows in two stages:

1. **A storage area belongs to exactly one host.** The host reserves it at the storage system, which turns others away. This is simple and safe.
2. **Several hosts share an area.** This comes only with the [cluster](cluster.md). Every VM then has exactly one owner, and the majority of hosts allocates the space.

If a storage system does not support reservations, KernVisor refuses it for shared operation.

### Relation to the cluster

- Shared storage makes migrations fast, because only memory has to move.
- After a host failure, a VM starts on another host with the same data.
- **The storage system itself becomes the most important single part.** It needs two controllers, two power supplies and mirrored disks. The instant mirror between hosts works without such a device.

### Step A: iSCSI

- Runs over ordinary network cards. 10 Gbit/s makes sense, see [Faster network cards](improvements.md).
- Belongs in its own network or VLAN, because iSCSI transfers the data without encryption of its own.
- Hosts identify themselves to each other with CHAP. Checksums for every packet are switched on.
- Free counterparts for testing are available in Linux.

### Step B: Fibre Channel

- **One card family first.** Proposal: QLogic with 16 or 32 Gbit/s (2690 and 2740 series). The open FreeBSD driver serves as a model.
- **Code from Linux cannot be taken over.** It is under the GPL, KernVisor is under the MIT licence.
- **Card firmware:** many cards need a file from the manufacturer. It may be passed on [only unmodified and only for authorized products](https://scancode-licensedb.aboutcode.org/qlogic-firmware). KernVisor uses the firmware on the card if possible, or lets you upload the file during setup.
- **Assignment on the switch and storage** (zoning): the web interface shows the worldwide unique address of every card for copying.
- **FC over Ethernet (FCoE) is not planned.** Red Hat already [marked its software as deprecated in RHEL 7.4](https://access.redhat.com/node/3136321).
- **Hardware for testing is essential.** Our emulator does not reproduce an FC card.

### Step C: NVMe over TCP

In a [comparison by Dell](https://www.delltechnologies.com/asset/en-us/products/storage/industry-market/h18892-nvme-transport-performance-comparison.pdf), NVMe over TCP at 25 Gbit/s was about level with FC at 32 Gbit/s for writes and up to 20 % behind for reads. iSCSI was the slowest there. Dell sells such systems, so the comparison is not independent. For new setups without an existing FC network it is still a good path.

## What happens in which failure

| Failure | Behaviour | Loss |
|---|---|---|
| One path to the storage fails | the second path takes over, alarm | none |
| All paths fail | VMs pause and continue as soon as the storage is back | none, as long as the host keeps running |
| Storage system fails for good | restore from the backup | changes since the last backup |
| Storage area is full | warning from 80 %, affected VMs pause | none |
| Internet fails during the backup | continues after the last finished part | none |
| S3 reports wrong credentials | alarm, older backups remain | none, the new backup is missing |
| Someone deletes backups with stolen credentials | locked backups remain | none within the lock period |

## What already fits in the source code

| Available | Still needed |
|---|---|
| Uniform interface for disks (`struct blk`) | simultaneous requests instead of one after the other |
| Simple SCSI commands for CD and USB (`scsi_rw`) | large storage, reservation, several paths |
| Flush down to the disk for SATA and NVMe | the same for remote storage |
| Backup to NFS with schedule, retention and resume (`nas.c`) | S3 as a second target with the same rules |
| Outgoing HTTPS connections (`tls.c`) | certificates of common providers: RSA signatures and verification through certificate authorities |
| SHA-256 (`crypto.c`), a checksum per block | signing in to S3 (signature version 4) and encryption of the backups |
| Time from a time server and lookup of its name (`clock.c`) | name lookup for S3 as well. A correct clock is required for signing in |

## Order of implementation

| Step | Content | Done when |
|---|---|---|
| 1 | S3 as a target for complete, encrypted backups | a backup is complete after ten interruptions and can be restored on another host |
| 2 | Lock against deletion, check of what the provider supports | attempts to delete within the period fail |
| 3 | Shared layer and iSCSI, one host per storage area | a VM survives the failure of a path under load without errors |
| 4 | Fibre Channel with one card family | the same tests pass on real hardware |
| 5 | Transfer only changes to S3 | every backup stays readable even after older ones are deleted |
| 6 | Shared storage areas in the cluster | no test has two hosts writing to the same VM |
| 7 | NVMe over TCP | measurements show an advantage over iSCSI |

## Still to be decided

- **Which hardware is available?** FC cards, switch and storage system determine the first card family. Without an FC network, iSCSI or later NVMe over TCP is cheaper.
- **Which S3 storage?** The provider must support the lock against deletion.
- **Booting from FC storage:** KernVisor itself keeps starting from a local disk for now.

## Limits of this research

The statements about other solutions come from the linked sources. No measurements of our own exist. Whether the firmware on the cards named here is sufficient has to be shown by a trial with real hardware.
