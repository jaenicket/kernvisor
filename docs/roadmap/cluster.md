# Cluster operation: proposals

**English** · [Deutsch](../geplant/cluster.md)

**Status:** Draft, nothing has been implemented yet.

## Goal

Several KernVisor hosts work as a group. They are managed in one interface, their settings are the same everywhere, and if a host fails, its VMs start on another one.

## What already exists

| Building block | Use for the cluster |
|---|---|
| Moving VMs between two hosts, including live (`move.c`) | maintenance without downtime, load distribution |
| Encrypted connection, verified by fingerprint (`tls.c`, `move.c`) | hosts recognize each other securely |
| Tracking changed blocks during a transfer (`bk_dirty`) | transfer only changes instead of whole disks |
| Mirror on two disks (`mir.c`) | model for resynchronizing after a failure |

## Three ways to provide the VM disks

| | A: Periodic copy | B: Synchronous mirror | C: Shared storage |
|---|---|---|---|
| Principle | changes go to a second host, for example every minute | a write only counts once both hosts have saved it | all hosts use the same disks on a NAS |
| Loss after a failure | the changes since the last copy | confirmed data is kept | confirmed data is kept |
| VM speed | hardly affected | depends on the network | depends on the NAS |
| Requirement | normal network | fast, dedicated network between the hosts | fail-safe NAS, otherwise everything stops when it fails |
| Effort | medium | high | medium |

**Recommendation:** start with A and later make B selectable per VM. Both work without an additional storage device and build on existing parts.

## Suggested stages

Each stage is useful in itself.

1. **Form the group.** A host joins after its fingerprint has been compared. From then on, the hosts identify themselves to each other with their own keys. The interface of every host shows all hosts and VMs, and moves work without signing in again.
2. **Synchronize settings.** Accounts, rights, networks, pools, schedules and the list of VMs are the same on all hosts. Address, keys and disks remain a matter of the individual host.
3. **Copy VMs (option A).** For each VM you choose the target host and interval. A copy only counts once it is complete; until then the previous one stays valid. Starting it on the other host is triggered by hand.
4. **Automatic restart.** If a host fails, another one starts its VMs, provided enough memory is free.
5. **Synchronous mirror (option B)** for VMs that must not lose any data.
6. **Distribute load.** The group suggests moves and carries them out itself if you wish.

## Keeping synchronization safe

- **The majority decides.** Changes apply once more than half of the hosts have saved them. The proven Raft algorithm is suited to this. Without a majority, the settings remain readable but unchanged.
- **Three votes.** With two hosts there is no majority left after a failure. A small third device without VMs of its own can vote as a witness.
- **Never the same VM twice.** If a VM ran on two hosts, its data would diverge. Each host may therefore only run a VM with a time-limited permission. If it loses contact with the majority, it stops the VM before the time runs out. Another host only starts it after that time plus a reserve.
- **Protection against hangs.** If a host hangs, a hardware watchdog should restart it before the time runs out.
- **Consecutive numbers.** Every takeover increases a number. A returning host recognizes from it that its state is outdated and synchronizes before continuing.

## Open points

- Today a host manages at most 16 VMs. The group needs its own, larger list and unique identifiers for each VM.
- The list of changed blocks must survive a host restart, otherwise a full comparison is needed afterwards.
- TPM state, UEFI settings and snapshots need their own rules for copying.
- Live migration currently requires identical processors and the same version. For updates without downtime, neighboring versions must work together.
- Rust: The cluster part would be a good, self-contained starting point because it processes a lot of data from the network.

## How to measure success

Three hosts in the emulator, with tests that randomly switch off hosts, cut connections and delay packets. No VM runs twice, and no confirmed setting is lost.
