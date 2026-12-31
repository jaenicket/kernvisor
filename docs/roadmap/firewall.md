# Built-in firewall for hosts and VMs: proposals

**English** · [Deutsch](../geplant/firewall.md)

**Status:** Draft, nothing has been implemented yet.

## Goal

KernVisor itself decides which connections are allowed: to the host, to each VM and from each VM. The protection sits in the virtual switch, outside the guest systems. Even someone who takes over a VM cannot turn it off from there.

## What already exists

| Building block | Use for the firewall |
|---|---|
| Virtual switch (`sw_in` in `net.c`) | the traffic of all VMs passes through here, so one checkpoint is enough |
| Protection against forged senders | rules can rely on the VM's MAC address |
| Separate networks and VLANs | coarse separation, to which the firewall adds fine-grained rules |
| Few open services on the host | ports 443 and 80, plus replies to ping |
| Trial period for network settings | model for making sure nobody locks themselves out |

## Two areas

| | Firewall for the host | Firewall for VMs |
|---|---|---|
| Protects | web interface and moving VMs | each VM individually or a whole group |
| Typical rule | administration only from certain addresses | “Web server: only 80 and 443 from outside” |
| Default | as today, everything allowed | as today, everything allowed |

## Three ways to check

| | A: Individual packets | B: With connections | C: Looking into the content |
|---|---|---|---|
| Principle | each packet on its own, by address, protocol and port | remembers allowed connections and lets replies through | recognizes applications and attacks |
| Handling | replies need their own rules | simple, one rule per service | complex |
| Memory and CPU time | very little | little, one entry per connection | a lot |
| Effort | low | medium | very high |

**Recommendation:** A for the host, because it only offers a few fixed services, and B for the VMs. C is better left to dedicated systems running as a VM. Promiscuous mode for this already exists.

## What a rule looks like

| Field | Example |
|---|---|
| Direction | incoming or outgoing |
| Remote side | everyone, one address, a range such as `192.168.1.0/24`, a VM or a group |
| Service | TCP, UDP or ICMP, with a port or range |
| Action | allow or drop |
| Log | record if wanted |

Rules apply from top to bottom; the first match decides. A default for each direction comes last. **Templates** such as “Web server”, “Remote maintenance only” or “No internet” save typing.

## Suggested stages

Each stage is useful in itself.

1. **Limit access to the host.** A list of allowed addresses for the web interface, with ping optionally turned off. New rules apply on trial for three minutes first.
2. **Rules per VM.** Incoming and outgoing, for IPv4 and IPv6, with remembered connections and templates.
3. **Groups.** One list of rules applies to all VMs in a group.
4. **Overview and log.** Hits per rule and dropped connections, also through the existing syslog forwarding.
5. **Protection against overload.** Limits for new connections per VM.
6. **In the cluster.** Rules and remembered connections move along when a VM is moved.

## What matters

- **Way back in:** The host firewall can be turned off at any time on the host's screen.
- **Treat IPv4 and IPv6 alike.** Otherwise a path would stay open that nobody notices.
- **Essentials keep working:** ARP, DHCP and IPv6 neighbor discovery need special handling, otherwise a VM loses its network.
- **Fragmented packets:** Fragments without port information must not bypass a rule. At first, the firewall drops them for VMs with rules.
- **Fixed limits:** The list of connections is limited per VM. One VM thus cannot use up the memory of the others.
- **Rights:** Only accounts that may manage everything can change rules.
- **Existing VMs** keep their behavior. The firewall only takes effect once it is turned on.

## Open points

- Rules need space in the stored settings and belong in the backup of the host settings.
- VMs that may send under foreign addresses need a decision of their own.
- Promiscuous mode shows the traffic of the network. It must be decided whether before or after the check.
- Speed must be measured, especially with many small packets.
- **Rust:** The checkpoint processes untrusted packets and is well separated. It is suited to being written in Rust from the start.

## How to measure success

Two VMs and a remote side in the emulator. Tests check every type of rule over IPv4 and IPv6, send randomly altered and fragmented packets and fill the list of connections. Forbidden traffic never arrives, allowed traffic always does, and the host stays reachable.

## What the firewall does not replace

Up-to-date guest systems, secure passwords and the router's firewall remain important. It cannot see the content of encrypted connections.
