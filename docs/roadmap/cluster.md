# Running as a cluster: concept

**English** · [Deutsch](../geplant/cluster.md)

**Status:** draft of 31 December 2026, none of this is implemented yet. All times are proposed starting values that tests still have to confirm.

## In short

- **Goal:** the failure of a host interrupts VMs only briefly, and stored data survives.
- **Setup:** three hosts, or two hosts and a small device acting as a witness.
- **Data:** important VMs write to two or three hosts at the same time. For less important ones, a copy at intervals is enough.
- **Safety before speed:** when in doubt, the cluster pauses a VM rather than starting it twice.
- **Models:** DRBD for the data, Raft for the decisions, Proxmox for shutting down faulty hosts.

```mermaid
flowchart LR
  A["Host A<br>VM running, copy 1"] <-->|"data"| B["Host B<br>copy 2"]
  A <-->|"votes"| C["Host C or witness"]
  B <-->|"votes"| C
  A <-->|"votes"| B
```

## What "as little loss as possible" means

Each VM gets a protection level:

| Level | Missing after a host failure | The VM | Suited to |
|---|---|---|---|
| **1 Backup** (available today) | changes since the last backup | is restored by hand | everything, in addition to the other levels |
| **2 Copy at intervals** | changes since the last copy, for example one minute | restarts on another host | test systems, slow networks |
| **3 Instant mirror** | nothing the guest was told is safely stored | restarts on another host | databases, servers, the normal case |
| **4 Running shadow** | nothing, memory survives too | continues with almost no pause | rare special cases, later |

At level 3, anything that existed only in memory is lost, just as in a power failure. Modern file systems and databases are prepared for this.

**No cluster replaces a backup.** Whatever is deleted or encrypted inside a VM is gone from all copies at once.

## What other solutions show

| Solution | Method | What KernVisor adopts |
|---|---|---|
| **Proxmox VE** | Majority of at least three votes. A host without a majority restarts itself through a watchdog [after 60 seconds](https://pve.proxmox.com/wiki/High_Availability), failover typically takes about 2 minutes. | self-shutdown with a watchdog, a third vote |
| **Proxmox replication** | Copy at intervals, [from one minute, default 15 minutes](https://pve.proxmox.com/wiki/Storage_Replication). Changes since the last copy can be lost. | level 2, transfer changes only, reverse the direction after a move |
| **DRBD 9** | In [protocol C](https://manpages.debian.org/buster/drbd-utils/drbd.conf-9.0.5) a write counts only once it is on all disks. Only [whoever reaches the majority](https://linbit.com/blog/split-brain-ibm-drbd-quorum) may write. | level 3, witness without data, list of changed areas, verification run |
| **DRBD for VMs** | Without a majority, [suspend I/O instead of reporting errors](https://kb.linbit.com/linstor/linstor-quorum-policies-and-vm-environments/), otherwise guests switch their file systems to read-only. | pause the VM, then resume or discard it |
| **Ceph** | [Three copies, at least two must confirm](https://documentation.ubuntu.com/canonical-microceph/stable/snap/explanation/canonical-ceph-reference-architecture/data-persistence-mechanisms/) is the usual setting. | three copies for especially important VMs, a minimum per VM |
| **VMware vSAN with two hosts** | Writes to both at once, [a witness decides after a failure](https://core.vmware.com/resource/vsan-2-node-cluster-guide). The host without a majority powers off its VMs. | the same layout for two hosts |
| **Windows Server with two hosts** | [Four copies, two per host](https://learn.microsoft.com/en-us/windows-server/storage/storage-spaces/nested-resiliency). Survives a host failure and a disk failure at the same time. | combine the existing mirror inside a host with the mirror between hosts |
| **Hyper-V Replica** | [Every 30 seconds, 5 or 15 minutes](https://learn.microsoft.com/en-us/windows-server/virtualization/hyper-v/replication-overview), with test start and several older states. | test start in an isolated network, keep older states |
| **VMware Fault Tolerance** | A second VM runs alongside. It needs a [10 Gbit/s network, and the default limit is 4 such VMs per host](https://docs.vmware.com/en/VMware-vSphere/8.0/vsphere-availability/GUID-57929CF0-DA9B-407A-BF2E-E7B72708D825.html). | level 4 only as a later addition |
| **Remus** (research) | Up to 40 checkpoints per second, network replies wait for the copy. [Cost in the experiment: 31 to 103 % more run time](https://www.usenix.org/legacy/event/nsdi08/tech/full_papers/cully/cully_html/index.html) when compiling a kernel. | the method for level 4. The price shows why level 3 should be the normal case |

**The common lessons:** without a third vote there is no safe automatic restart. A faulty host must be able to shut itself down. And only what is really stored more than once may be confirmed.

## Recommended setup

| Setup | Survives | Assessment |
|---|---|---|
| Two hosts | restart by hand only | for level 2 only |
| **Two hosts and a witness** | the failure of any one device | good starting point |
| **Three hosts** | the failure of any one host, missing copies are rebuilt | **recommended** |
| Five hosts | the failure of two hosts for decisions, for data depending on the number of copies | for larger environments |

- **Witness:** a small program on a single-board computer or NAS. It votes but stores no VM data. It never runs as a VM in the same cluster.
- **Two separate network paths** between the hosts, using different cards and switches. One of them for data only, if possible.
- **Disks:** mirrored inside each host if desired, as is already possible today.
- **Power:** an uninterruptible supply, ideally a separate one per host. If power fails everywhere at once, no cluster helps.
- **Spare capacity:** the remaining hosts need enough free memory for the VMs of the largest host. The web interface warns when this is no longer the case.

## Building block 1: shared decisions

A small log, identical everywhere, records which hosts belong to the cluster, which VM may run where and which copies are current. It uses **Raft**, a well-studied and widely used method.

- A change counts once more than half of the votes have stored it **on disk**. Only then does a host reply, [as etcd also requires](https://github.com/etcd-io/raft).
- Whoever no longer reaches a majority gives up leadership.
- A host that was only briefly cut off asks first before it triggers a new election. That way it does not disturb operation.
- Hosts join or leave the cluster one at a time.
- A host whose disk no longer responds also gives up leadership. A "half alive" host is more dangerous than a dead one.
- Without a majority the web interface stays readable. VMs and settings cannot be changed then.

**What is shared:** accounts and permissions, networks, pools, schedules, VMs with their protection level, copies and run permissions. **What stays per host:** address, keys, disks and network cards.

## Building block 2: every VM runs at most once

Two safeguards work independently of each other.

**First safeguard: a time-limited permission.** A host may run a VM only while its permission is valid. It renews the permission with the majority every second.

| Time since the last renewal | What happens |
|---|---|
| 0 to 10 seconds | Everything keeps running, short disturbances go unnoticed |
| 10 seconds | The host pauses its VMs. If the connection returns and nobody has taken over, they continue |
| 15 seconds | If the host could not pause the VMs, the watchdog restarts it |
| 20 seconds | Only now may another host start the VM |

- The running host counts from **sending** its request, the majority from its **arrival**. The permission therefore always ends at the running host first.
- What counts is elapsed time, not the time of day. A clock set wrongly does no harm. The 5-second margin covers differences between the timers.
- Care pays off here: a [study of time-limited rights in Raft](https://www.arxiv.org/pdf/2512.15659) names bugs in widely used implementations.
- Without a hardware watchdog, automatic restart stays switched off and the web interface explains why.

**Second safeguard: the takeover number.** Every takeover increases a number. Every write carries it, and the copies reject older numbers. Even a forgotten host can no longer overwrite anything.

## Building block 3: the data

### Level 3: instant mirror

1. The guest writes. The host writes locally and sends the data to the other copies at the same time.
2. The guest gets its confirmation once all current copies have **accepted** the data.
3. When the guest asks for durable storage (flush), the host waits until **all current copies have written their cache to disk**.

**If a copy fails**, the order is fixed: first the majority records that this copy is outdated. Only then does the host confirm further writes. An outdated copy can therefore never become the valid one by accident.

After that, the VM's setting decides how many current copies are required at minimum:

| Copies | Minimum | After a copy fails |
|---|---|---|
| 2 | 1 | The VM keeps running without further protection until the second copy is back. An alarm points this out |
| 2 | 2 | The VM pauses until two copies are available again. The safest choice for the data, at the price of downtime |
| **3** | **2** | **The VM keeps running and is still stored twice. Recommended for the most important VMs** |

### Level 2: copy at intervals

- The host briefly freezes the state of the disks and transfers only what has changed. One host can serve several targets.
- A copy counts only when it is complete and verified. Until then the previous one stays valid.
- Some older states are kept. This also helps when something was deleted inside the VM.
- Before enabling automatic start at this level, the cluster asks during setup whether the possible loss is acceptable.

### Self-healing

- **Briefly disconnected:** only changed areas are transferred again. The list for this is stored on disk and survives a restart.
- **Gone for longer:** after 10 minutes a new copy is created on a third host if there is room.
- **Verification run:** once a month the cluster compares all copies using checksums. If one differs, it reports this and aligns it with a copy proven to be good.
- **Read errors:** unreadable areas come from another copy. The mirror inside a host can already do this today.
- **Priority:** VMs come first. Synchronization uses only spare capacity, with a minimum speed so that it is sure to finish.

## Building block 4: restart after a failure

1. A host stops responding. After 5 seconds the web interface shows a warning.
2. After 20 seconds the permission has safely expired.
3. The majority chooses a host with a current copy and enough free memory.
4. The VMs start by importance and in their configured order.
5. If there is not enough room, less important VMs stay off. An alarm names them.

**Interruption:** about 20 to 30 seconds, plus the start of the guest.

- If a VM fails three times, the cluster stops trying and reports the reason.
- VMs that stand in for each other can be pinned to different hosts.
- A returning host first takes on copies only. VMs move back only on request.
- **Planned maintenance works without downtime:** VMs move away while running, then the host restarts, one host after the other.

## What happens in which failure

This assumes three hosts and level 3 with two copies.

| Failure | Loss | Effect |
|---|---|---|
| A disk fails in a host with a mirror | none | none |
| Host with the running VM fails | only unsaved data in memory | restart on the host with the second copy |
| Host with the second copy fails | none | VM keeps running, a new copy is created on the third host |
| Witness or third host fails | none | VMs keep running, another failure would be critical, alarm |
| One network path fails | none | the second path takes over |
| A host is completely cut off from the network | as for a host failure | it pauses its VMs, the majority starts them |
| A host hangs | as for a host failure | the watchdog restarts it, then the majority starts the VMs |
| All hosts lose each other | none | all pause their VMs and continue once the connection is back |
| Power failure everywhere | only unsaved data in memory | after booting, the majority finds the current copies and starts the VMs |
| Both hosts with copies are lost for good | changes since the last backup | restore from the NAS |

## Connection between the hosts

- A permanent connection over TLS. Both sides identify themselves with their own keys, no passwords needed.
- A new host joins with a one-time code after the fingerprint has been compared. A removed host loses all rights immediately.
- Separate connections for decisions and data, so that a large synchronization does not delay any signs of life.
- Short delays matter. Proxmox requires [less than 5 milliseconds](https://github.com/proxmox/pve-docs/blob/master/pvecm.adoc) for its cluster network, a good guide value here too.
- With 1 Gbit/s, at most about 110 MB per second can be mirrored. Many VMs that write a lot need [faster network cards](improvements.md).
- Neighbouring versions must understand each other, otherwise updates without downtime are impossible.

## What already fits in the source code

| Available | Still needed |
|---|---|
| A flush from the VM reaches the disk with SATA and NVMe (`disk_flush`) | the same over the network to the copies |
| Mirror across two disks with a state record and resync (`mir.c`) | copies on other hosts, per VM instead of for the whole datastore |
| List of changed blocks (`bk_dirty`) | stored permanently, for several targets at once |
| Settings in two copies with a checksum (`store.c`) | a shared log with a majority |
| Live migration (`move.c`) | without signing in again, handing over the permission |
| TLS with fingerprint (`tls.c`) | mutual proof of identity with keys |
| At most 16 VMs per host | a larger shared list with unique identifiers |
| No watchdog yet | a driver for the watchdog of common mainboards |

## Order of implementation

Every step is useful on its own and ends with a clear check.

| Step | Content | Done when |
|---|---|---|
| 1 | Pair hosts, shared view, migration without signing in | a removed host no longer has access |
| 2 | Raft, shared settings, witness | no test loses a confirmed change |
| 3 | Copy at intervals, start on the other host by hand | every interruption leaves a complete copy |
| 4 | Permission, watchdog, automatic restart | no test ever runs a VM twice |
| 5 | Instant mirror with two and three copies | all confirmed data is there after every failure |
| 6 | Self-healing, verification run, updates without downtime | the cluster survives a week of constant failures |
| 7 | Load balancing | migrations never use up the spare capacity for a failure |
| 8 | Running shadow, if wanted | the benefit justifies the measured cost |

Raft and the message format are good candidates to be written in [Rust](rust.md) from the start.

## How robustness is tested

**Rules that must never be broken:**
1. No VM runs on two hosts at the same time.
2. Whatever was confirmed to the guest as stored is still there after a failure, as long as one current copy exists.
3. A confirmed change to the settings is never lost.
4. An outdated copy is never started without an explicit decision.

**The tests:**
- **Simulation:** millions of random sequences with lost, duplicated and delayed messages, crashing hosts and inaccurate timers. Every error can be repeated exactly from its seed value.
- **Emulator:** three hosts that tests deprive of power, network or disks in the middle of their work. A program inside the VM logs every confirmed write and compares afterwards.
- **Real hardware:** watchdog, network cards and disk caches in particular can only be tested reliably there. Until then, automatic restart counts as experimental.

## Still to be decided

- **Number of hosts:** this determines whether the witness is needed right from the start.
- **TPM, UEFI settings and snapshots:** TPM and UEFI settings are to be mirrored too. Snapshots stay on their host for now.
- **Second site:** remote hosts are suited to the copy at intervals. The instant mirror is meant for the same building.

## Limits of this research

The statements about other solutions come from their linked documentation; no comparison measurements of our own exist. The times for KernVisor are planned and not yet measured.
