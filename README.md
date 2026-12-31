# KernVisor 0.67

**English** · [Deutsch](README.de.md)

A standalone type-1 hypervisor for x86-64 with its own kernel. It is written from scratch using public documentation
(Intel SDM, AMD APM and the ACPI, AHCI, NVMe, xHCI, EHCI, UHCI, OHCI and virtio specifications) and contains no VMware code.

![KernVisor web interface with four VMs](docs/wiki/bilder/startseite.png)

**Download:** Ready-made ISO files are available under [Releases](https://github.com/jaenicket/kernvisor/releases). The illustrated [wiki](https://github.com/jaenicket/kernvisor/wiki) is in German. What comes next is on the [roadmap](ROADMAP.md).

> **Status:** KernVisor has so far been tested in emulators only, not on real hardware. Use it for learning and experimenting, not for important data.

**Language:** The user interface is currently in German. This page names buttons and menus in English and adds the German label in italics, for example “More” (*Mehr*).

## Virtualization technology
KernVisor uses **hardware-assisted virtualization**, the virtualization functions built into the processor:

| Processor | CPU virtualization | Memory virtualization |
|---|---|---|
| Intel | VT-x (VMX) with Unrestricted Guest | Extended Page Tables (EPT) |
| AMD | AMD-V (SVM) | Nested Paging (NPT) |

- **Own hypervisor:** KernVisor's kernel controls these functions directly (`vmx.c`, `svm.c`). It is **not based on KVM, Xen, Hyper-V or VMware**, and no Linux runs underneath it.
- **Full virtualization:** Guest systems run unmodified. KernVisor emulates PC devices such as IDE, AHCI and an Intel network card itself.
- **Faster with virtio:** If the guest has virtio drivers, it can use virtio devices for disk and network (paravirtualization).
- **Third-party components in the VMs:** SeaBIOS or OVMF serves as the firmware. The bundled Linux is only a guest system.
- **No KVM or QEMU source code:** Neither is part of the kernel. KernVisor does reproduce two **interfaces** known from emulators, because the firmware expects them: QEMU's `fw_cfg` and the Bochs graphics extension. The code for both is its own.
- **QEMU and Bochs** serve as test environments. The patches in `tests/` modify QEMU for this purpose, are under its license (GPL-2.0) and are not included in the ISO.

## Installation
1. Write the ISO to a USB stick (Rufus in DD mode, balenaEtcher or `dd`), or insert it as a CD in a test VM.
2. In the BIOS/UEFI setup, enable Intel VT-x or AMD-V (SVM), disable Secure Boot and set SATA to AHCI.
3. Boot from the medium and choose “Install KernVisor” (*KernVisor installieren*). “Try without installing” (*ohne Installation ausprobieren*) does not change any disk.
4. Select a disk and type `LOESCHEN` (German for “erase”). **This erases all data on that disk.**
5. Remove the medium and restart.

**Updating:** If KernVisor is already on the disk, the installer offers an update with A.
VMs, disks and ISOs are kept. After that you cannot go back to an older version.

## Host network cards
KernVisor includes drivers for common wired cards for the host's own network connection:
- **Intel** Gigabit and 2.5 Gigabit (PRO/1000, I210 to I226 and related series).
- **Realtek** (RTL8139C+, RTL8168/8111 and RTL8169).
- **AMD PCnet-PCI** (Am79C970), which is among other things the default card in VirtualBox.

These cards cover the vast majority of computers and virtual environments. As no real hardware is available for testing at the moment, the drivers have been tested in emulators (QEMU) that reproduce the same cards. If KernVisor finds a card it does not know at startup, it says so on the screen; one of the cards listed above will then help.

**Two cards for better resilience.** With two to four of these cards in the host, one does the work and the others stand by. If the active card loses its link, the next one takes over after about a second. The host keeps its address, and
open connections of the VMs and the web interface continue. An alarm names the card without a link, and the “Overview” (*Überblick*) lists all cards. Once the cable is connected again, that card becomes the new spare.
Connect all cards to the same network, ideally to two different switches. The host detects a failure on the line to the switch. It does not notice if something is interrupted further on. The cards do not share the load.
With PCnet cards, an unplugged cable cannot be detected.

## Web interface and network
1. Connect the network cable. The host obtains an address via DHCP and shows it on the screen.
2. On the host, press `W` and then `P` and set a password with at least 8 characters. Until then the web interface stays locked.
3. In the browser of a computer or phone on the same network, open `https://<address>` and sign in as `admin`.
   On the first visit the browser shows a warning because the host issues its own certificate. Compare the SHA-256 fingerprint in the
   certificate with the one the host shows under `W`. If they match, you can confirm the exception.

In the browser you can create, start, shut down and delete VMs, use their screens, upload ISO files directly,
change CDs, read the log and restart the host. You change the host's address and VLAN
in the browser under “Networks” (*Netzwerke*) or on the host with `W`.

Under “Networks” you can also give the host a **name** of your choice. It appears at the top of the web interface and in the title of the browser tab and helps tell several hosts apart, which is handy when you move VMs between computers.

Without further settings, all VMs are connected through a virtual switch to the “home network” (*Hausnetz*), that is, the host's network, each with its own MAC address.
They get their address from the same router as your other devices. The switch drops packets with a forged source MAC.

**Allow foreign source addresses:** By default the switch only lets each VM send under its own MAC address; if a guest changes its address or sends under a different one, the packets are dropped. For special cases such as nested virtualization (a hypervisor inside the VM with its own inner VMs) or load balancing, you can allow this per VM under “More” (*Mehr*) with *fremde Absenderadressen zulassen*. The switch then remembers the address the VM used last and also delivers replies to it. The setting takes effect immediately, even while the VM is running, and applies to both network cards of the VM. Leave it off where you do not need it; the protection makes it harder for one VM to pose as another.

**Promiscuous mode (receive all packets):** Normally a VM only receives packets addressed to it, plus broadcasts. For a VM that is meant to capture or monitor traffic (such as an intrusion detection system), you can turn on promiscuous mode per VM under “More” (*alle Pakete im Netzwerk empfangen*). The VM then sees all traffic on its network, including traffic between other VMs. This setting also takes effect immediately and applies to both network cards. Packets for other recipients are still delivered as usual; the listening VM merely gets an additional copy.

## Separating VMs from each other
In the browser you can create up to 8 further networks under “Networks”. You choose which one a VM uses when you create it or under “More”, even while the VM is running. With “Rename” (*Umbenennen*) you can give a network a new name later; its VMs stay connected, so there is nothing to set up again.
- **Between VMs only:** without a connection to the outside or to the host. Either enter addresses in the VMs themselves or let the host assign them: under “Networks”, tick “Assign addresses” (*Adressen vergeben*) next to the network. Each VM in this network then automatically gets a fixed address from `10.<net>.0.0/24` at startup (VMs start at `.20`), without a DHCP server of your own. No router is needed; the VMs reach each other directly.
- **Over the network cable with a VLAN:** Packets on the cable carry the VLAN number (802.1Q). Your network switch must pass this VLAN tagged on the port
  of the host. The VMs themselves do not notice.

VMs in different networks cannot reach each other through the virtual switch. A router outside can still connect VLANs.
The switch drops packets that a VM tags with a VLAN number itself.
After changing networks while running, the VM usually needs a new address, for example by restarting.

**Security:** The connection is encrypted with TLS 1.2 (ECDHE, P-256, AES-GCM or ChaCha20). The host redirects HTTP requests to
HTTPS. Each host generates its own key. It is stored unencrypted on the disk, as are the VMs. The certificate is valid for
800 days and is replaced when the address changes or shortly before it expires; the fingerprint then changes. A fixed address avoids this.
Even so, do not expose the web interface to the internet.

## Installing your own operating system in a VM
The easiest way is to upload the ISO in the web interface. Without a network it works like this:
1. Copy the operating system's ISO file to a normal USB stick formatted with FAT32, exFAT or NTFS. It may be in a folder,
   up to three levels deep. FAT32 only holds files up to 4 GB; use exFAT or NTFS for larger ones. Eject the stick in Windows before you unplug it. A stick written as an image or a CD works too.
2. In KernVisor press `I`, select the ISO and import it with Enter. The stick is no longer needed after that. It is only read, never changed.
3. Create a VM with `N` and choose the ISO as the guest system, start it with `S` and open the console with `C`.
4. The VM first boots from its disk. If the disk is empty, it boots from the CD. Esc during startup shows a boot menu.

A step-by-step guide with screenshots is [in the wiki (German)](https://github.com/jaenicket/kernvisor/wiki/VM-an-der-Konsole-installieren).

## Processor cores
KernVisor uses up to 32 processor cores of the computer. Core 1 takes care of the network, web interface and screen, the others run the VMs.
If they are not enough, core 1 helps out. A VM with its own system gets 1 to 8 processors, at most as many as the host has cores.
You can set this when creating the VM and later in the browser under “More” while the VM is off. The bundled Linux uses one.
More processors only help programs that use them. One or two are usually enough to begin with.

You can also start KernVisor in a VM to try it out, provided that VM passes through VT-x or AMD-V. Give it at most as many processors as the computer has free cores. If a core temporarily gets no CPU time, the others have kept working since version 0.63.

If a computer with several cores does not start properly, press `e` in the boot menu, add the word `nosmp` at the end of the line with `mode=run` and
boot with Ctrl+X. Everything then runs on one core.

## Memory
A VM gets 64 MB to 60 GB. You can change this in the browser under “More” while the VM is off. For more than 3 GB the guest system must be 64-bit.

**Overcommitment (more memory promised than present).** The host does not assign a VM its memory at startup but only when the guest actually writes to a page. Untouched pages share a single read-only zero page; on the first write the page gets its own copy (copy on write). The host works in pages of 4 KB. When about half of a 2 MB region is in use and enough memory is free, the host merges it into one piece so that the processor can access it faster. The total memory promised to all VMs may therefore exceed what is installed: for example, you can start six VMs with 1 GB each on a host with 3 GB. The overview shows how much has been promised in total and reports “overcommitted” (*überbelegt*) once this exceeds the host's entire memory.

The host also reclaims empty pages from running VMs on its own. It searches in turn in small steps; depending on the size of the VMs, one round takes 20 seconds to a few minutes, and it searches faster when memory runs low. “Empty” means that the page contains only zeros. When a guest deletes files or ends programs, their old contents usually remain in memory. From the outside such pages still look used. The balloon device, described below, exists to get them back as well. The search pauses during a live migration and while a snapshot with memory is taken.

**Returning memory with the balloon device.** VMs with the bundled Linux and VMs with virtio devices have a balloon device (virtio-balloon). Linux includes the driver and loads it automatically. It does three things:

- **Report free memory.** When the guest frees memory, it reports this, and the host usually gets it back within seconds, even if it still holds old contents. Linux supports this from version 5.7, for example Ubuntu from 22.04. Newer versions keep up to an eighth of the memory for themselves for a while.
- **Give memory back when it is scarce.** If less than 10 % of the host's memory is free, the host asks the running VMs for memory step by step. A VM always keeps its reservation and at least half of its memory. Once more than 20 % is free again, it gets everything back.
- **Respect the limit.** If a VM has a limit, the guest sees correspondingly less memory once the driver has loaded and budgets accordingly. It is best to set the limit while the VM is off.

The overview shows per VM whether memory return is active and how much is in the balloon. The balloon is missing with IDE and AHCI devices, and in VMs that were suspended in version 0.58 or earlier until their next restart.

If a VM uses more than the host has left and nothing more can be reclaimed, the host pauses that one VM with a message instead of endangering the whole host.

**Reservation and limit per VM.** Under “More” you can set two limits per VM, even while it is running:
- **Minimum memory (reservation).** The host keeps this amount free for the VM as soon as it runs, no matter how much the other VMs need. An important VM is thus guaranteed its memory even under heavy overcommitment. The host only starts a VM if the reservations of all running VMs fit into the host together; otherwise it reports that the promises exceed the memory.
- **Maximum memory (limit).** The VM never uses more than this amount, even if the guest asks for it. This restrains a single greedy VM so that it does not take memory away from the others. 0 means “unlimited”. The limit always lies between the reservation and the configured memory of the VM.

Reservation and limit complement priority under overcommitment: the reservation secures a VM its minimum, the limit caps another. If a guest really needs more than its limit allows, it behaves with a balloon driver as if too little memory were installed. Without the driver, the host pauses the VM at the limit with a message.

**Resource pools: memory for a whole group.** Next to each group in the web interface is the button “Pool”. It sets two values that apply to all VMs of the group together:
- **Reserve** (*Reservieren*). The host keeps this amount free for the group, even while no VM is running in it. Other VMs cannot use it. Reservations of individual VMs in the group count towards this amount.
- **Assign at most** (*Höchstens vergeben*). The configured memory of all powered-on VMs in the group stays below this limit in total. A VM that would exceed it only starts once there is room in the group again; the host states the figures. A pool therefore never causes a running VM to run short of memory.

Up to 8 pools are possible. Setting both fields to 0 ends a pool; the group remains. Pools apply per host and are included in the backup of the host settings. Accounts with administrative rights may change them. CPU time is still distributed per VM.

## Virtual devices
When you create a VM with your own ISO, you choose its devices. While the VM is off, you can change the choice in the browser under “More”.
- **virtio:** fast, the best choice for Linux.
- **IDE + Intel network:** a disk on the IDE channel and an Intel PRO/1000 network card (82540EM) for systems without virtio drivers.
- **AHCI/SATA + Intel network:** a disk on an AHCI controller (as in current hardware) and the same Intel network card. For newer systems without virtio drivers, especially Windows, which has a built-in AHCI driver. Faster and more modern than IDE. Boots with BIOS and, since 0.60, also with UEFI.

All variants have an APIC, an I/O APIC and a mouse. In the browser, a click on the screen captures the mouse and Esc releases it. You can change the choice at any time while the VM is off; the guest usually finds its disk again by itself because it recognizes it by its identifier. Existing VMs keep their current setting unchanged.

## System information for the guest (SMBIOS/DMI)
The firmware gives every VM complete SMBIOS tables (DMI), the information a real computer provides about itself: manufacturer, model, BIOS with version and date, mainboard, chassis, processor with core and thread count, and memory. KernVisor enters itself as the manufacturer **KernVisor** with the model **KernVisor Virtual Machine** and the running version; the number of cores and memory size match the VM.

The guest reads this information without extra software: on Linux, for example, through `/sys/class/dmi/id` or `dmidecode`, on Windows through System Information (msinfo32) and the usual inventory and management software. This mainly helps Windows guests and tools that recognize or list devices by this identification, and brings the VM closer to a real computer. The tables are available with BIOS and UEFI boot and with both device variants.

## Booting with BIOS or UEFI
When you create a VM with your own ISO, you choose whether it boots with BIOS or UEFI. UEFI suits newer systems and disks over 2 TB.
BIOS is the default and starts a little faster. Stay with your choice after the installation, because an installed system usually only boots that way.
To change it, use the field “Boot with” (*Start mit*) in the browser under “More” while the VM is off.

A VM's UEFI settings, such as the boot entries of the operating systems, are kept in the datastore and take 1 MB per VM.
A clone takes them over. Snapshots do not contain them. If the VM finds nothing bootable, it tries the network (PXE).

## TPM and Secure Boot for VMs
VMs with UEFI can have their own TPM 2.0 and Secure Boot. You choose both when creating the VM in the field “Security” (*Sicherheit*) or later under “More” while the VM is off.

- **TPM 2.0** is a security component that stores keys and measures the boot process. Operating systems use it, for example, to encrypt their disk and unlock it at startup without a password.
  Each VM has its own. Its contents are kept in the datastore next to the UEFI settings, in two copies to guard against power failure.
- **Secure Boot** only allows boot files whose signature matches Microsoft's keys. This applies to Windows and many Linux systems, for example Ubuntu, Debian and Fedora.
  If an installation ISO does not boot with it, turn off Secure Boot for this VM.

Good to know:

- It is best to turn on Secure Boot before the installation. A later change alters the measurements. A disk encrypted with the TPM will then ask for its recovery key.
- Always keep recovery keys outside the VM.
- Clones, backups and migrated VMs keep the contents of the TPM so that encrypted disks can still be opened. A clone then has the same TPM identity as the original.
  It gets a new one if you remove the TPM once and add it again. This erases the old contents.
- Disk snapshots do not contain the TPM. Snapshots with memory contain it and revert it as well.
- A suspended VM with a TPM can only be resumed with exactly the same KernVisor version. Shut such VMs down before an update. Live migration also needs the same version.
- The TPM computes on the host in a sealed-off area without rights to the rest of the system. If its contents are damaged, for example by a modified backup file, only the TPM of that VM reports an error. The host and the other VMs keep running.
- The contents of the TPM are stored unencrypted in the host's datastore and in the backup files. It protects against attacks from the network and inside the guest, not against people with access to the host.
- The Secure Boot keys and all settings that only the firmware may change are also protected from attackers with full rights inside the guest. As soon as the operating system takes over, the firmware locks them.
  If someone then changes them bypassing the firmware, the host restores them at the next restart or shutdown and records this in the log. The operating system can still change boot entries and other permitted variables.
- The operating system may extend the Secure Boot revocation list (dbx) but not shorten it. The host does not accept new keys in PK, KEK and db from a running operating system, not even from its updates.
  Microsoft's certificates from 2011 and 2023 are already included. You can add your own keys in the firmware's setup menu, or from the operating system as long as there is no platform key (PK) yet.

## Snapshots and clones
A snapshot captures the state of the disk, even while the VM is running. For a running VM it can also include the **memory**.
- **With memory** you return to exactly that moment, with all open programs: power off, revert, “Resume” (*Fortsetzen*). While the snapshot is taken, the VM keeps running
  and only pauses briefly at the end. The snapshot additionally needs as much space as the VM's memory and can be used any number of times.
- For this, memory size, processors, network cards and device type must be set as they were at the time of the snapshot. It only fits the same type of processor. After a
  KernVisor update, it may be that only the disk can be reverted; the host will tell you. Connections from that time usually no longer exist.
- **Without memory** the VM starts after reverting as if after a power failure. Such a snapshot is cleanest if the VM was shut down beforehand.
- Up to 8 snapshots per VM. Each reserves as much space in the datastore as the VM's disks take up together.
- If a VM has two disks, a snapshot captures both at the same moment and reverts them together.
- Reverting works while the VM is off. Everything saved after the snapshot is lost, including newer snapshots.
- While a snapshot exists, the first write to each region takes a little longer because the old contents are saved first.
- A power failure does no harm: a revert that has begun continues at the next start.
- Deleting also works while the VM is running; only the newest snapshot needs the VM to be off. A sole snapshot can always be deleted.
- A **schedule** creates snapshots automatically: in the browser under “Snapshots” and “Schedule” (*Zeitplan*) with weekdays, time and the number of snapshots
  to keep (1 to 7), on the host with `M` and `P`. The oldest scheduled one is only removed once the new one is saved. If there is not enough space for
  both, it goes first. Snapshots you created yourself are left alone. If the host was off at the scheduled time, it makes up for the snapshot after starting. If
  nothing has changed on the disks, no new one is created. The host's clock applies, see below.
- Snapshots are on the same disk and do not replace a backup. For that there is “Back up” (*Sichern*), see below.

A clone is an independent copy with its own disks and its own MAC addresses. The source must be powered off.

## Overview of all VMs
“Overview” (*Überblick*) shows all VMs at a glance in the browser without opening each one. At the top are the host's figures: how many VMs are running, the total CPU load, the used and promised memory (marked “overcommitted” if more is promised than present) and the free datastore space. Below is one row per VM with status, CPU load, used and configured memory including reservation and limit, and the current disk and network throughput. The table refreshes itself, with running VMs at the top. You can quickly see where a lot is going on and where there is room.

At the very bottom is the **health of the disks** in the host: condition, temperature, wear and operating hours. The host reads them from the disk itself every 30 seconds (SMART for SATA, the health log for NVMe).
With SATA, each manufacturer defines the meaning of some values itself, so wear is only a guide there. If a disk gives no information, the table says so. The host does not query USB drives.
The display often warns in time, but not always: some disks fail without any sign. Regular backups remain important.

For each running VM the host also shows its **IP address**, in the overview below the name and under “More” with the network details. No extra software is needed in the guest: the virtual switch simply reads the address from the VM's network traffic as soon as it has one and sends something. If a VM has several addresses, the one seen last is shown. It disappears after the VM is powered off.

Under “More” the host also shows the **host name** of a running VM if the guest sends it when obtaining its address (DHCP option 12, as most systems do). The bundled Linux uses the name of the VM. This needs no extra software in the guest either.

Under “More” you can also give each VM a short **note** (*Notiz*), for example what it is for or who looks after it. It appears in the overview below the name and survives restarts. A move to another host takes it along.

Also under “More” you can assign a VM to a **group** (*Gruppe*, a folder) of your choice, such as “Server”, “Test” or “Customer network”. The overview then lists the VMs under group headings, VMs without a group first, followed by the groups in alphabetical order. This helps to keep track of many VMs. A group initially only organizes the view. If you wish, it becomes a resource pool, see “Memory”. The group is not carried over when cloning or moving to another host.

## Usage history
“Usage” (*Auslastung*) shows the history in the browser: how much CPU time, disk and network traffic a VM or the whole host uses over time. You can choose the last
10 minutes, the last hour or the last day. Move through the chart with the mouse or arrow keys to see exact values.
- For a VM, 100 % CPU means that all its processors are fully busy; for the host, that all cores are working for VMs.
- The history is kept in memory and starts afresh after the host restarts. The day consists of averages over 5 minutes each.

## Distributing CPU time
Under “More” you set how much CPU time a VM gets. Both settings take effect immediately, even while the VM is running.
- **Priority:** It only matters when more VMs want to compute than the host can handle. “High” (*hoch*) then gets twice as much as “normal”, and “normal”
  twice as much as “low” (*niedrig*), calculated per processor of the VM. As long as cores are free, a low priority does not slow anything down.
- **Maximum CPU time in %** (*Rechenzeit höchstens in %*)**:** The VM never uses more, even if the host has nothing else to do. 100 % means all of its processors without a limit.
  With a small number, the system in the VM starts correspondingly slower.

**The VM's clock under load:** If a VM has to wait, KernVisor delivers the missed ticks of its timer (PIT) one after another afterwards, up to a backlog of two seconds. The clock therefore also stays right in systems
that count time in ticks, such as DOS or older Linux versions. If a system takes longer to handle a tick than the time until the next one, there is always time left for its programs.

A clone takes over the settings; a backup file does not contain them.

## Limiting network speed
Under “More” you can set how fast the network of each VM may run at most (*Netzwerk höchstens in MBit/s*, 0 = unlimited). This takes effect immediately, even while the VM is running. A VM with a lot of traffic thus does not take the whole line away from the others. The host keeps count and drops packets above the limit; the guest then slows down by itself, as on a slower line. The limit applies **per direction**: outgoing and incoming traffic may each run up to this speed, as with a network card of that speed. It covers both network cards of a VM together. The overview shows the limit for the VM concerned. A clone takes it over; a backup file does not contain it.

## User accounts
In addition to `admin`, you can create up to 8 accounts with their own passwords in the browser under “Users” (*Benutzer*).
| Role | Rights |
|---|---|
| view only (*nur ansehen*) | see status and usage |
| operate VMs (*VMs bedienen*) | also start, shut down and power off VMs, change CDs, use screen and keyboard, read the log |
| manage everything (*alles verwalten*) | like `admin` |

An account initially sees all VMs. With “VMs” next to the account or when creating it, you can restrict it to selected VMs:

- All other VMs are invisible to the account and cannot be reached through direct requests either.
- New, cloned, restored and migrated VMs are granted individually as needed.
- The host log is not available because it names all VMs. ISO images, networks and the usage of the whole host remain visible.
- Accounts with the role “manage everything” always see all VMs.

The host checks role and permissions on every request; changes take effect immediately. Every account can change its own password.
The password of `admin` can be reset on the host's screen with `W` and `P`; this signs out all accounts.

In the browser, the “Users” dialog lists everyone currently signed in under **“Active sessions”** (*Angemeldete Sitzungen*), with account, role, address and since when. **“Sign out”** (*Abmelden*) ends another session immediately; that person must then sign in again. You end your own session as usual with “Sign out” at the top right. Only accounts with administrative rights can see and use this list. You can tell who has access at the moment and lock out a session if in doubt. (Sessions expire after 12 hours anyway and end when the host restarts.)

## Second disk and second network card
You add both in the browser under “More” (*Festplatten* and *Zweite Netzwerkkarte*), or on the host with `Z`. The VM must be off.
- **Second disk:** It separates data from the operating system, for example. In the VM you set it up like a newly installed one; on Linux it is called
  `/dev/vdb` (virtio) or `/dev/sdb` (IDE). The bundled Linux does this itself and shows it under `/daten`. Adding and deleting works as long as
  the VM has no snapshots. Deleting it loses its contents; the first disk remains unchanged.
- **Second network card:** It has its own MAC address and its own network. A VM can thus become a router between the home network and
  a network for VMs only, for example. You can change its network even while the VM is running.

Clones and backups contain both disks and both cards. Backups of VMs with second devices need at least KernVisor 0.15 to restore.

## Enlarging disks and renaming VMs
You will find both in the browser under “More” (*Festplatten* and *Umbenennen*) and on the host with `G` and `U`. To enlarge a disk, the VM must be off and have no snapshots.
If something else already follows the disk, it moves within the datastore. This temporarily needs space for the old and the new disk.
The old disk remains valid until the new one is completely ready. If the power fails before that, everything stays as it was and you start the operation again.

In the VM's operating system you then enlarge the partition and the file system, on Linux for example with `growpart` and
`resize2fs` or with GParted.
The bundled Linux does this itself at the next start. A VM without a disk gets one this way. Disks cannot be made smaller.

## Web interface in its own VLAN
The host and its web interface are initially in the home network. In the browser, under “Networks”, use “Change” (*Ändern*) to put them in their own VLAN and
assign a fixed address. VMs in the home network then no longer reach the host directly, and your VMs keep running during the change.
Your network switch must pass the VLAN tagged on the port of the host.

To keep you from locking yourself out, new settings made in the browser apply on trial first. Sign in at the new
address within three minutes and they stay. Otherwise, and after a restart during this time, the previous ones apply again. Changes made directly on the host with `W` apply immediately.
VMs in a network with the same VLAN number can still reach the host.

## IPv6 for the host
IPv6 is off at first. You turn it on in the same dialog as the VLAN or on the host with `W` and `I`. The host always creates a link-local address (fe80)
itself. For all other addresses you have the choice:

- **Automatically from the router**: one address for each range your router announces, at most three. If the router points to DHCPv6, the host also asks there for an address.
- **Fixed address**: You enter it yourself, for example `fd00::50/64`. The host first checks whether another device already uses it and then shows a note.
- **Always via DHCPv6**: The host asks the DHCPv6 server even if no router points to it, and only takes that address.

In the browser, put the address in square brackets, for example `https://[fd00::50]`. The certificate only names the IPv4 address; the fingerprint on the
host's screen applies to both.

Connections the host opens itself also use IPv6: moving VMs, name resolution and time synchronization. It learns routers and DNS servers
from the router announcement, and DNS servers also via DHCPv6. If no router announces itself in your network, enter one with the fixed address. That
router then also answers name queries. If one of several announced routers fails, the host uses another.
Changes made in the browser apply on trial first here too.

Public IPv6 addresses can in principle be reached from the internet. Keep access from outside blocked in the router. This is usual for home routers.
Your VMs use IPv6 independently of this setting.

## Datastore on two disks (mirror)
With a second disk in the host, KernVisor can keep a complete, continuously updated copy: of all VMs, snapshots and ISOs, of the settings and of the system itself. **If one of the two disks fails, your VMs keep running.** The host can then also start from the remaining one alone.

**Setting it up:** Open the “Overview”. Under “Disks of the host” (*Datenträger des Hosts*), each free disk offers “Use as mirror” (*Als Spiegel nutzen*). **This erases all data on that disk.** Filling runs in the background, the VMs keep working, and the progress is shown in the same row. The mirror only protects you once it says “in sync” (*auf demselben Stand*).

**Suitable disks:** The second must be at least as large as the first and have the same block size (512 or 4096 bytes). SATA and NVMe can be mixed; the slower one then determines the write speed.

**If a disk fails:** An alarm names it. Shut the host down when convenient, replace the disk and choose “Use as mirror” for the new one again. If the computer then finds no system, it is still booting from the new, empty disk. In that case choose the other one as the boot device in the BIOS or UEFI.
If a failed disk reappears later, the host does not use its outdated contents. You can set it up again as a mirror or carry on without one.

Good to know:
- If a disk can no longer read individual places, the host fetches them from the other one and rewrites them.
- After a power failure the host compares both disks in the background and evens out differences. If the host had been idle for about 20 seconds before, this is not needed.
- An update from the installation medium covers both disks. Leave both connected for this.
- “Remove mirror” (*Spiegel entfernen*) deletes the copy on the second disk; the datastore itself remains.
- **A mirror does not replace a backup.** Whatever is deleted or damaged in a VM is immediately gone on both disks. Also back up important VMs to another device.

## Host clock
In the browser, set the time zone under “Networks” in “Host clock” (*Uhr des Hosts*). Daylight saving time then changes automatically, following the rules of the EU or
the USA. If you wish, the host synchronizes its clock over the network (NTP); a public time server of the Physikalisch-Technische
Bundesanstalt, Germany's national metrology institute, is suggested. A device in your own network works too; many routers offer this. Synchronization is off until you turn it on.

The host also sets the computer's clock, to universal time (UTC). Your VMs read the same clock: Linux handles this correctly; on other
systems, configure inside the VM that the hardware clock runs on universal time. If the time server is given by name, the host asks the DNS server from
DHCP or, with a fixed address, the router. If it gets no answer, it tries IPv6. As usual with NTP, synchronization is not encrypted.

The system log follows this clock as well: each line starts with date and time in your time zone, for example `[28.12.2026 14:05:31]`. In the browser under “Log” (*Protokoll*) and on the host under `L`, you can see at once when a VM started, who signed in or when a message came up. Until the clock is set, the computer's factory time counts.

In the browser under “Log” you can download the entire log as a text file with “Download” (*Herunterladen*), for example to keep it or pass it on. “Clear” (*Leeren*) resets it; this button is only available to accounts with administrative rights, and the clearing itself is recorded as the next entry.

**Sending the log to a server:** Under “Networks”, in “Send log to server” (*Protokoll an Server senden*), enter a server address. The host then sends every new log line immediately to this server as a syslog message (RFC 3164) over UDP, usually to port 514. You can thus collect the logs of several hosts in one place, for example on an rsyslog or syslog-ng server, and keep them even if a host restarts. Enter the IP address of the server (IPv4 or IPv6); the setting is only available to accounts with administrative rights. As usual, syslog over UDP is not encrypted, so use it within your own network.

## Alarms
The host constantly monitors itself and shows a band of **alarms** above the VMs in the web interface as soon as something needs attention. It currently reports:
- **The datastore is running low**: below 15 % free as a warning, below 5 % as critical, each with the remaining free space.
- **Maintenance mode is on**: a quiet reminder that the host is not starting any VMs at the moment.
- **A VM reports an error**: with the name of the VM and the reason.
- **A snapshot was not created**: if the last snapshot of a VM failed.
- **A backup to the network storage did not succeed**: with the reason, until the next one succeeds.
- **A network card has lost its link**: noting which card carries the network now. If you unplugged the cable on purpose, the alarm disappears at the host's next restart.
- **The datastore is no longer mirrored**: with the name of the disk that has failed or is missing.
- **A disk of the host needs attention**: if it expects to fail itself, can no longer read some places, is nearly worn out or is very warm.

Every alarm clears itself as soon as its cause is gone, for example when space is free again or maintenance mode ends. The host also records alarms and all-clears in the log, so they arrive in a log sent to a server too. Every account sees the alarms of the VMs it has access to; alarms about the whole host are visible to everyone.

## Backing up the host settings
Under “Networks”, use “Back up” (*Sichern*) to save the host's settings as a file. Your browser downloads a clear text file in JSON format (`kernvisor-einstellungen-JJJJ-MM-TT.json`, named after the date). It contains the name of the host, the network and IPv6 settings, the time settings including the time server, the virtual networks and the user accounts with their roles. You thus have your setup in writing and can easily enter it again after a reinstallation or look it up when needed.

The file deliberately contains no passwords and no keys, so you can keep it without risk. Only accounts with administrative rights can create the backup.

**Restoring:** With “Restore” (*Wiederherstellen*) you select such a file and apply it, which is handy after a reinstallation. The host reads the **name**, the **time settings** including the time server and the **virtual networks** (each with VLAN and address assignment) from it; a network that already exists under the same name is skipped. The **network address of the host** and the **accounts** are deliberately not applied: you set the host address yourself afterwards so that you do not lock yourself out by accident, and the accounts need new passwords anyway, which are not in the backup. Most settings are thus back with one click after a reinstallation instead of being entered by hand. Restoring is also only available to accounts with administrative rights.

## Maintenance mode
Under “Networks” you turn on **maintenance mode** (*Wartungsmodus*) before servicing or shutting down the host. While it is on, the host does not start any VMs: neither from the web interface or the host's screen nor at boot (autostart is paused). VMs that are already running continue undisturbed; you can shut them down or suspend them at your leisure. The web interface clearly shows “⚙ Wartungsmodus” next to the name so that this state is not overlooked.

If maintenance mode is on and VMs are still running, the button **“Suspend running VMs”** (*Laufende VMs anhalten*) appears. It suspends all running VMs at once and saves their state, which is handy before you shut down or service the host. With “Resume” (*Fortsetzen*) the VMs later continue at exactly the same point; you do this by hand so that nothing starts on its own while you work.

As soon as you end maintenance mode, autostart catches up with the VMs that should start with the host. You can thus safely prepare a host for a restart or servicing without VMs starting at the wrong moment. The setting is only available to accounts with administrative rights.

## Starting with the host: order and delay
Under “More” (on the host with `A`) you set a VM to start automatically with the host. You can also define for each VM:

- **Start order** (*Start-Reihenfolge*)**:** a number from 1 upwards. VMs with a smaller number start first. VMs without a number (0) start last, in the order in which they were created. A database server can thus come up before the applications that need it.
- **Delay afterwards** (*Wartezeit danach*)**:** how many seconds the host waits after this VM before starting the next (up to 600). This gives a VM time to provide its services before the next one starts. The VM that has already started keeps running normally during the delay.

Suspended VMs that are to continue with the host join the queue. Without a delay and without an order, all of them start quickly one after another.

## Suspending and resuming VMs
“Suspend” (*Anhalten*) writes the memory, processors and devices of a running VM to the datastore and stops it. “Resume” (*Fortsetzen*) loads everything back, and
the VM continues at exactly the same point. In the browser both buttons are next to the VM; on the host's screen use `X` and `F`, and `S`.
A suspended VM uses no memory and survives the host being switched off, even a power failure.

- When shutting down or restarting the host, you can choose whether running VMs are shut down or suspended. Suspended VMs continue
  automatically after the host's next start.
- The state temporarily needs as much free space in the datastore as the VM has memory.
- While a VM is suspended, its disks, snapshots, processors and memory cannot be changed. “Discard state” (*Zustand verwerfen*) releases them again.
  For the VM this is like a power failure: unsaved data in its memory is lost.
- Resuming only works with the same processor and the same KernVisor version. Shut VMs down before an update.
- Existing network connections may drop after a longer pause. The bundled Linux corrects its clock itself; on other systems
  it is slow until time synchronization over the network takes effect.

## Backing up and restoring VMs
In the browser, “More” and then “Back up” (*Sichern*) saves a VM as a file ending in `.kvsicherung`, or directly to network storage if you wish (see below). Empty areas of the disk are
left out. The file contains the disks, memory size, processors, device type, UEFI settings and the contents of the TPM, but not snapshots and inserted ISOs.
Keep the file on another device.

**The VM may keep running.** The backup shows its disks exactly as they were at the moment it began. If the VM changes something in the meantime, the host keeps the old
contents in the free part of the datastore for that time (up to 16 GB). If there is not enough space, the backup ends with a message and the VM continues undisturbed.
A copy made this way starts as if after a power failure: modern file systems and databases are prepared for that. The cleanest backup is that of a VM that has been shut down.
Powering on and off and suspending work during the backup; deleting, enlarging and reverting wait until it is finished.

“From file” (*Aus Datei*) creates a new VM from it, also on another host with KernVisor. It gets its own MAC addresses and is first connected with
all cards to the home network. Existing VMs remain unchanged. Checksums detect damaged and incomplete files; in that case no VM is created.
**The file is not encrypted** and contains everything on the VM's disks. VMs with more than 2 TB of disk cannot be backed up yet.

## Automatic backups to network storage (NAS)
The host backs up VMs to network storage on its own, on demand or on a schedule. No open browser is needed.
1. Turn on the **NFS service** on the network storage (version 3, over TCP) and share a folder for reading and writing with the host's address. Devices from Synology, QNAP
   or TrueNAS offer this, as does any Linux computer.
2. Under “Networks”, in “Backups to network storage” (*Sicherungen auf ein Netzlaufwerk*), enter the IPv4 address and the full path of the share, for example `/volume1/sicherungen`. “Save and check” (*Speichern und prüfen*) briefly
   creates a file there and reports the free space. You only need the user and group numbers if a particular user is to write on the network storage.
3. “More”, “Back up” writes the VM to the network storage now. The **schedule** is there too: weekdays, time and how many backups to keep (1 to 30).

- A file only gets its final name once the network storage has confirmed that everything is saved. Only then does the oldest one go. Files ending in `.teil` are unfinished.
- If the connection breaks, the host waits up to three minutes and continues at the same point. If the network storage restarts in the middle, the backup starts over to be safe.
  After a failure, the host tries twice more at ten-minute intervals. An alarm states the reason until a backup succeeds again.
- Several VMs take turns. If the host was off at the scheduled time, it makes up for the backups.
- The schedule only deletes files that it created itself for this VM on this host. What you back up by hand stays. The file name contains the VM, host and time. After renaming
  the VM or the host, retention starts afresh; you then delete older files yourself.
- **Getting VMs back:** “Backups” (*Sicherungen*) shows everything in the folder (up to 512 files), including from other KernVisor hosts. “Restore” (*Wiederherstellen*) creates a new VM from it. Your VMs can thus also return to
  a freshly installed host as soon as the network storage is entered there.
- NFS transfers data **unencrypted**, and the files are unencrypted too. Use a network you trust and restrict the share to the host's address.
- Every backup is a full one. It needs as much space as is used on the VM's disks. Clones and migrated VMs start without a schedule.

## Exchanging VMs with VMware and VirtualBox
**Exporting:** “More”, “Back up” and then the format “OVA for VMware and VirtualBox” (*OVA für VMware und VirtualBox*). The host first reads through the disks once; the
list of VMs shows the progress. The download then starts by itself, so leave the page open until then. If the file is not fetched within two minutes, the export ends and
the VM is free again. “End export” (*Export beenden*) works at any time. The file contains the description (OVF 1.x, virtual hardware version 13), SHA-256 checksums and the
compressed disks (VMDK, streamOptimized).

**Importing:** Besides KernVisor's own backups, “From file” (*Aus Datei*) also accepts these files:
- an `.ova` file,
- an `.ovf` file together with all its `.vmdk` files, as ESXi exports a VM. Select all files at once.
- a single `.vmdk` file in streamOptimized format. You then enter memory, processors and boot type yourself.

Name, memory, processors, boot type (BIOS or UEFI) and up to two disks and network cards are taken from the description. If the
file contains checksums, the host compares them. If something does not match, no VM is created.

Good to know:
- **Devices change.** VMware does not know virtio, so the disks are attached to a SATA or IDE port there. Conversely, VMs with SCSI or NVMe get SATA in KernVisor,
  or virtio if you wish. Current Linux systems cope with this. The network card often has a different name in the guest afterwards; adjust the network settings there.
- **Not included** are snapshots, inserted ISOs, UEFI settings, Secure Boot and the contents of the TPM. Turn off encryption that depends on the TPM (such as BitLocker) beforehand.
- The bundled Linux only runs in KernVisor and cannot be exported as an OVA.
- VMware Tools have no function in KernVisor and can be removed.
- The exchange has been tested with `qemu-img`, with recreated files of ESXi and VirtualBox, and with an Ubuntu that boots in QEMU with SATA and an Intel network card. It has not yet been tested with a real
  ESXi.

## Taking over VMs from another host
If you have two computers with KernVisor on the network, one fetches a VM directly from the other. In the browser of the new host, click “From another host” (*Von anderem Host*):
1. Enter the IPv4 or IPv6 address of the other host and compare the fingerprint shown with that host's screen (key `W`).
2. Sign in with an account of the other host that may manage everything. The password is not stored.
3. Choose “Move” (*Umziehen*) or “Copy” (*Kopieren*) for a VM.

- **Live migration:** If both computers have the same processor and the same KernVisor version, the VM keeps running while its disk and
  memory are transferred. What changes in the meantime follows in ever shorter rounds. For the last one the VM pauses briefly and then continues on the new
  host at the same point, with all open programs. If it constantly writes a great deal, the pause is longer. If the move is interrupted, it continues on the
  old host, after a minute at the latest. The new host needs enough free memory. A suspended VM can be moved as well.
  Only use this between your own hosts, because the new host relies on the state the old one sends.
- If the processors differ, the VM is first shut down and starts on the new host after moving. When copying, the original then starts again.
- When **moving**, the VM keeps its MAC addresses, priority, CPU limit and autostart. The original is only deleted once everything is safely stored on the new host
  and nobody has started the original in the meantime. It is kept in the event of a power failure or interruption.
- When **copying**, the copy gets its own MAC addresses.
- Snapshots, inserted ISOs and schedules are not moved. The VM is first connected to the home network. An inserted CD is ejected afterwards.
- The transfer is encrypted, including the disk contents. Only one takeover runs at a time; you may close the browser window.

## Keyboard controls on the host
| Key | Effect |
|---|---|
| N | create a new VM, with your own ISO or the bundled Linux |
| I | manage ISO images: import from USB stick or CD, delete |
| E | change or eject the CD in the VM's drive |
| S / X | start or resume the VM / shut down, suspend or power off immediately |
| C or Enter | open the VM's console, return with F12 or Ctrl+] |
| M | snapshots of the VM: create (N), revert (Z), delete (D), schedule (P) |
| K | clone the VM |
| U | rename the VM |
| G | enlarge or add a disk |
| Z | add or remove the second disk and second network card |
| A | toggle autostart |
| D | delete the VM including its disks |
| W | network and web interface: address, password |
| L | system log |
| P / R | shut down / restart the host; running VMs are shut down or suspended first |

## Shutting down VMs
If you shut down an operating system in the VM, the VM then powers itself off (ACPI). From the host, use `X` and `H`, or
“Shut down” (*Herunterfahren*) in the browser. This works like briefly pressing the power button: the guest ends its programs and powers off.
The installation and boot process of a system usually do not respond to it yet. For that there is “Power off immediately” (*Sofort ausschalten*, `X` and `A`).

When the host is shut down or restarted, all VMs are shut down first. The host waits up to 90 seconds; pressing Enter on the host continues
immediately. VMs that are still running then, or that do not know ACPI, are powered off hard.

## Requirements
- 64-bit CPU with Intel VT-x, EPT and Unrestricted Guest (from about 2010) or AMD-V with Nested Paging
- at least 1 GB of RAM, a disk of 256 MB or more on SATA (AHCI) or NVMe, with 512-byte or 4096-byte sectors (4Kn). From disks with 4096-byte sectors KernVisor only boots with UEFI; this is due to the computers' BIOS
- For the network, a card from Intel (PRO/1000 to I226, 1 and 2.5 Gbit/s) or Realtek (8168, 8111, 8169). Wi-Fi, 10 Gbit cards and
  Realtek 8125 are not supported yet.
- Keyboards via PS/2 or USB and USB sticks on all common controllers: USB 3 (xHCI), USB 2 (EHCI) and USB 1.1 (UHCI, OHCI). Both also work behind USB hubs, for example in the monitor or keyboard, up to five in a row and with at most 15 ports per hub.
- If a computer hangs on a USB controller at startup, the word `nousb` helps: press `e` in the boot menu, append it to the line with `kernvisor.elf` and boot with `F10`. KernVisor then leaves all USB devices alone

## Limits of this version
- Access to virtual devices is always handled by one core at a time. Computing runs in parallel; many small I/O operations share the throughput.
- Linux systems with BIOS or UEFI boot are suitable. The devices for Windows are prepared, but Windows itself has not been tested yet.
- TPM and Secure Boot have been tested with Linux. This meets two requirements of Windows 11, which has not been tested yet. The TPM supports RSA with 2048 and 3072 bits, ECC with P-256 and P-384, and AES, but not RSA with 4096 bits.
- Graphics modes with 16 colors are not displayed. The mouse is only available in the browser, not on the host's screen.
- IPv6: The host ignores redirects from routers (ICMPv6 Redirect). When returning to an older version, a fixed IPv6 address does not apply there; the host then takes the one from the router.
- New disks are erased before their first start. For large disks this takes a few minutes; the list shows the progress.
- Each VM has at most 8 processors, 60 GB of RAM, two disks and two network cards. Up to 5 GB have been tested so far.
- On NTFS sticks, compressed and encrypted files and sticks with BitLocker cannot be read; KernVisor then shows a note. At most 8 ISO files appear per search.
- Scheduled snapshots only contain the disks, not the memory. Only one snapshot with memory can be created at a time.
- Live migration only works between computers with the same processor. High availability and clustering are missing.
- Memory overcommitment allocates on demand and shares empty pages. The host reclaims pages full of zeros during operation. Freed pages with old contents only come back if the guest has loaded the balloon driver and reports free pages (Linux from 5.7). If memory runs low and nothing can be reclaimed, the host pauses the VM concerned.
- The isolation of VMs is not hardened against side-channel attacks. Do not use it for important data.
- Tested with Ubuntu 20.04: second devices and disk enlargement, installation over the network with virtio devices, with both BIOS and UEFI, then operation with both device variants and with one or two processors. Other distributions have not been tested yet.
- So far tested in emulators only (QEMU, Bochs), not on real hardware. For network cards this particularly concerns
  Intel I217 to I226 and all Realtek cards the emulator does not reproduce.

## Building it yourself (Ubuntu 24.04)
    apt install gcc make binutils xorriso grub-pc-bin grub-efi-amd64-bin grub-common mtools dosfstools busybox-static acpica-tools \
      ovmf linux-source-6.8.0 flex bison bc libelf-dev libssl-dev lz4 cpio console-setup-linux python3 g++ nasm uuid-dev patch curl
    ./build.sh            # Result: build/kernvisor.iso; downloads and verifies the sources of third-party components

### Tests
Run `cd tests && python3 install_test.py sata-bios` (also `nvme-uefi`, `sata-uefi`, `nvme-bios`, `nvme4k-uefi` and `sata4k-uefi` for 4096-byte sectors; the last one needs a QEMU with `ide4k.patch`). This requires
QEMU 9 or later (environment variable `QEMU`), `ovmf fdisk` and the Python packages `pyte pillow`.

**Installation, guests and processors**
- `intel_test.py` needs `bochs` and an ISO built with `KV_DEFAULT=3 python3 mkimage.py /tmp/bochs.iso`.
- `web_test.py` checks the network, encryption and web interface and needs a QEMU with `libslirp`. `page_test.py` operates the web interface in Chrome and finds errors in the page's script.
- `ubuntu_test.py` installs Ubuntu over the network (with the addition `uefi` via UEFI), `acpi_test.py` uses it to check shutting down, `devices_test.py` the disk, network card and mouse.
- `apic_test.py` starts a small test system from `apicguest/`. Its time measurements need an otherwise idle computer.
- `smp_test.py` lets several VMs compute at once and powers them off and on under load. The environment variable `KV_SMP` gives the other tests several cores, `KV_VCPU` gives the Ubuntu tests several processors in the VM.
- `lock_test.py` checks the lock between the processor cores with more threads than processors. `takt_test.py` counts the timer ticks in VMs with little CPU time (test system in `takt.asm`, needs `nasm`).
- `uefi_test.py` checks UEFI boot with an ISO from `mkuefios.sh`: installation, booting from disk, stored settings and clones. `os_test.py` and `intel_iso_test.py` check other systems with an ISO from `mktestos.sh`.

**Memory and resources**
- `mem_test.py` checks VMs with more than 3 GB of memory, `overcommit_test.py` memory overcommitment, `reclaim_test.py` reclaiming empty pages during operation including checksums when memory is low.
- `balloon_test.py` checks the balloon device with the bundled Linux, `balloon_linux_test.py` with Ubuntu.
- `reserve_test.py` checks reservation and limit per VM, `pool_test.py` the resource pools and the alarms for VM errors and snapshots, `sched_test.py` priority and CPU limit, `netcap_test.py` the bandwidth limit per VM.
- `overview_test.py` checks the live values of the overview, `alarm_test.py` the remaining alarms, `health_test.py` the disk health including alarms.

**Snapshots, suspending and migration**
- `snap_test.py` checks snapshots and clones, `plan_test.py` the schedule and deletion during operation; `snap_model.c` runs them through many simulated power failures.
- `snapram_test.py` (parts a, b, c) checks snapshots with memory under interruption, power failure and load, `snapram_linux_test.py` the same with Ubuntu.
- `suspend_test.py` (parts a, b, c) checks suspending and resuming with power failure and host restart, `suspend_linux_test.py` the same with Ubuntu under load, with BIOS or UEFI and every disk type, `intel_suspend_test.py` in Bochs on the Intel path. `altstand_test.py` checks suspended VMs and snapshots from an older version.
- `peer_test.py` checks taking over a VM between two hosts (`a`), during operation (`c`), with forged counterparts (`b`) and over IPv6 (`peer_test.py d`). `peer_linux_test.py` moves an installed Ubuntu back and forth during operation. `trk_test.py` compares the memory copied alongside byte by byte and recounts typed characters.

**Disks, backups and file formats**
- `blk_test.py` compares random accesses on both sector sizes with a model. `mirror_test.py` and `mirror2_test.py` check the mirrored datastore.
- `grow_test.py` checks enlarging with relocation and power failure, renaming and the usage history, `grow_linux_test.py` enlarging with Ubuntu; `stats_model.c` runs the history through 30 hours.
- `second_test.py` checks the second disk and second network card with snapshots, clone, backup and power failure, `second_linux_test.py` the same in Ubuntu with BIOS and UEFI.
- `backup_test.py` checks backup and restore: comparison of every sector, interruptions, damaged files and power failure.
- `nas_test.py` backs up running VMs to a real NFS server (needs `nfs-ganesha nfs-ganesha-vfs rpcbind` and runs as root), on schedule and with disruptions; `nas2_test.py` uses its own server that fragments, loses or falsifies replies.
- `ova_test.py` checks the exchange of OVA files, `ova_linux_test.py` the same with Ubuntu in another system, `ova_fuzz.py` and `zip_test.py` the reading of damaged files.
- `fat_test.py` (needs `exfatprogs`) checks ISO files on sticks with FAT16, FAT32 and exFAT, `fat_live_test.py` starts a VM in trial mode directly from such a file.
- `ntfs_test.py` reads real NTFS images with fragmented files and a fragmented file table and damages them thousands of times (`ntfs_fuzz.c` with memory checking). It runs before `fat_test.py` and needs `ntfs-3g`.

**Network, clock and accounts**
- `net_test.py` checks the separation of networks and the VLAN tagging on the cable; `switch_model.py` runs the switch through random packets. `uplink_test.py` checks switching between two network cards in the host.
- `hostnet_test.py` checks the web interface's own VLAN with trial period, return and power failure.
- `ip6_test.py` checks IPv6 with its own counterpart, forged announcements and 6000 altered packets, `ip6_linux_test.py` with Ubuntu. `dhcp6_test.py` adds a DHCPv6 server with lease times, forgeries and over 3000 altered replies, as well as the fixed address and its storage. `ip6_out_test.py` checks the host's own connections with routers, DNS and time servers including forgeries.
- `clock_test.py` checks time synchronization, daylight saving time and forged replies; `clock_model.py` compares the time zones with the time zone database.
- `user_test.py` checks user accounts and roles, `access_test.py` access to individual VMs including attempts to bypass it.

**TPM, Secure Boot and UEFI settings**
- `tpm_test.py` checks the TPM and Secure Boot with an ISO from `mktpmos.sh` (Ubuntu's signed boot chain and `tpm2-tools`): recalculated measurements, a sealed secret, a rejected unsigned boot file and clones.
- `tpm_move_test.py` keeps the TPM computing while the VM is suspended, reverted to snapshots, backed up and moved between two hosts. `tpm_host.sh` builds the TPM as a normal program with memory checking, compares it with OpenSSL and alters commands at random (`tpm_fuzz.c`). `tpm_forge_test.py` feeds the host forged TPM contents.
- `nvram_test.py` attacks the UEFI settings from inside the guest (`nvangriff.c`), with the addition `alt` as a cross-check against a version without protection. `nvram_move_test.py` checks the same with suspending, snapshots and migration. `flash_fuzz.c` damages the settings at random on the development computer and cuts the power while saving.

**USB**
- `hub_test.py` checks keyboards and sticks behind slow and fast USB hubs, also when replugging. QEMU additionally needs `tests/qemu-hub.patch` for this: it adds fast hubs and strictly checks the data for the controller.
- `usb2_test.py` checks the same on EHCI, UHCI and OHCI and on EHCI with companions as on mainboards from around 2010. `usb_bochs_test.py` repeats the core of it in the Bochs emulator, whose implementation is independent. For `uhci` it needs a SeaBIOS without USB (`CONFIG_USB=n`), specified through your own `bochsrc` in `KV_BOCHSRC`.
- No emulator reproduces translators for slow devices in fast hubs on EHCI. This part follows the specification and has not been tested in practice yet.

### Notes on QEMU 10.0.2
`tests/qemu-10.0.2.patch` contains the workarounds for all three points below. Apply it with `patch -p1` in the QEMU 10.0.2 source code. Real processors are not affected by the first one.
- On AMD with several cores there is a race condition: `cpu_clear_ignne()` in `target/i386/tcg/system/fpu_helper.c` changes the field `hflags2` of the first core on FPU instructions
  of any core without a lock. In rare cases its nested paging flag is lost or returns after a VM exit.
  Then either a guest (“restart after triple fault”) or the emulated host restarts. Workaround: only change the field if `HF2_IGNNE_MASK` is set.
- Also rarely, QEMU delivers the same interrupt twice to a guest on AMD: `helper_vmrun()` in `target/i386/tcg/system/svm_helper.c` leaves the value `cs->exception_index` in place after
  `do_interrupt_x86_hardirq()`, and a simultaneous interruption of the emulator treats it as a new exception. A guest kernel then
  stops with a message. Workaround: set the value to -1 afterwards.
- QEMU rarely aborts with “assertion failed: bql_locked” because it omits one of its own locks when a VM accesses CR8.

## Third-party components on the ISO
- **BearSSL 0.6** (MIT, Thomas Pornin, unmodified, https://bearssl.org) is built into the kernel; the license text is on the ISO.
- **OVMF from EDK II** (BSD-2-Clause-Patent and other free licenses), built from the Ubuntu source package `edk2` 2024.02-2ubuntu0.10 with the settings in `guest/mkuefi.sh` and a small addition (`guest/uefi.patch`). The license text is on the ISO.
- **TPM 2.0:** the Trusted Computing Group's reference implementation by Microsoft (BSD, https://github.com/microsoft/ms-tpm-20-ref, revision `ee21db0a`) with the fixes in `src/tpm/referenz.patch`, including CVE-2025-2884, CVE-2026-6726 and CVE-2026-6727. It uses BearSSL for its computations. The license text is on the ISO.
- **The Secure Boot keys** come from Microsoft and Ubuntu and are taken from the Ubuntu package `ovmf`.
- **SeaBIOS 1.16.3** (LGPL-3.0, unmodified, https://github.com/coreboot/seabios, settings in `build.sh`).
- **Linux 6.8** (GPL-2.0), **BusyBox 1.36.1** (GPL-2.0) and **GRUB 2.12** (GPL-3.0) from the Ubuntu 24.04 source packages, unmodified. Sources: `apt source linux busybox grub2`.
- **Screen font:** Terminus (SIL OFL 1.1).

## Structure
`boot.S` startup and VM entry · `vmx.c` Intel · `svm.c` AMD · `smp.c` processor cores · `vm.c` devices and scheduler · `pcdev.c` PC devices for other systems · `ova.c` OVA and VMDK · `zip.c` Deflate · `apic.c` interrupts · `flash.c` storage of the UEFI settings and Secure Boot · `tpm.c`, `tpm/` TPM 2.0 · `e1000.c` Intel network card · `snap.c` snapshots · `clock.c` clock, time zone and time synchronization · `suspend.c` suspending and resuming · `backup.c` backup files · `move.c` takeover from another host · `store.c` partitions, datastore,
installation · `net.c` switch and TCP/IP · `ip6.c` IPv6 of the host · `nic.c` network cards · `tls.c` encryption · `web.c`, `page.html` web interface · `block.c` SATA/NVMe · `mir.c` mirror · `ntfs.c` NTFS · `fat.c` files on USB sticks · `xhci.c`, `input.c` keyboard · `usb2.c` older USB controllers · `con.c` screen · `ui.c` user interface

## License
KernVisor's own code is available under the [MIT License](LICENSE). Third-party components have their own licenses, see the [license notes (German)](LIZENZHINWEISE.md).
