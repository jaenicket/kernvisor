# Geplant

Diese Liste zeigt, was für KernVisor vorgesehen ist.

- [ ] **Schrittweise Umsetzung in Rust:** Zuerst wechseln die Teile, die fremde Dateien und Netzwerkdaten verarbeiten. So schützt die Sprache dort, wo es am meisten nützt, und KernVisor bleibt durchgehend lauffähig. [Vorschläge zur Umsetzung](docs/geplant/rust.md)
- [ ] **Betrieb als Cluster:** Mehrere Hosts arbeiten als Verbund und gleichen ihre Einstellungen und VMs laufend untereinander ab. [Vorschläge zur Umsetzung](docs/geplant/cluster.md)
