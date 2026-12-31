// ACPI-Beschreibung der virtuellen Hardware für Gäste mit eigener Firmware
DefinitionBlock ("dsdt.aml", "DSDT", 2, "KERNVI", "KVDSDT", 1)
{
    Scope (\_PR)
    {
        Processor (CP00, 0, 0, 0) {} Processor (CP01, 1, 0, 0) {} Processor (CP02, 2, 0, 0) {} Processor (CP03, 3, 0, 0) {}
        Processor (CP04, 4, 0, 0) {} Processor (CP05, 5, 0, 0) {} Processor (CP06, 6, 0, 0) {} Processor (CP07, 7, 0, 0) {}
    }
    Name (\_S5, Package () { 5, 5, 0, 0 })                       // Ausschalten: SLP_TYP 5
    Scope (\_SB)
    {
#ifdef MIT_TPM
        Device (TPM)
        {
            Name (_HID, "MSFT0101")
            Name (_CID, "MSFT0101")
            Name (_CRS, ResourceTemplate () { Memory32Fixed (ReadWrite, 0xFED40000, 0x1000) })
            Method (_STA) { Return (0x0F) }
        }
#endif
        Device (PCI0)
        {
            Name (_HID, EisaId ("PNP0A03"))
            Name (_UID, 0)
            Name (_ADR, 0)
            Name (_CRS, ResourceTemplate ()
            {
                WordBusNumber (ResourceProducer, MinFixed, MaxFixed, PosDecode, 0, 0, 0xFF, 0, 0x100)
                IO (Decode16, 0xCF8, 0xCF8, 1, 8)
                WordIO (ResourceProducer, MinFixed, MaxFixed, PosDecode, EntireRange, 0, 0, 0xCF7, 0, 0xCF8)
                WordIO (ResourceProducer, MinFixed, MaxFixed, PosDecode, EntireRange, 0, 0xD00, 0xFFFF, 0, 0xF300)
                DWordMemory (ResourceProducer, PosDecode, MinFixed, MaxFixed, Cacheable, ReadWrite, 0, 0xA0000, 0xBFFFF, 0, 0x20000)
                DWordMemory (ResourceProducer, PosDecode, MinFixed, MaxFixed, NonCacheable, ReadWrite, 0, 0xE0000000, 0xFEBFFFFF, 0, 0x1EC00000)
            })
            // feste Leitungen, passend zur Zuordnung durch SeaBIOS: Steckplatz 3 und 4 (Festplatten) = IRQ 11, 5 und 6 (Netzwerk) = IRQ 10, 7 (Ballon) = IRQ 11
            Name (_PRT, Package ()
            {
                Package () { 0x0003FFFF, 0, 0, 11 },
                Package () { 0x0004FFFF, 0, 0, 11 },
                Package () { 0x0005FFFF, 0, 0, 10 },
                Package () { 0x0006FFFF, 0, 0, 10 },
                Package () { 0x0007FFFF, 0, 0, 11 }
            })
            Device (ISA)
            {
                Name (_ADR, 0x00010000)
                Device (KBD)
                {
                    Name (_HID, EisaId ("PNP0303"))
                    Name (_CRS, ResourceTemplate () { IO (Decode16, 0x60, 0x60, 1, 1) IO (Decode16, 0x64, 0x64, 1, 1) IRQNoFlags () { 1 } })
                }
                Device (MOU)
                {
                    Name (_HID, EisaId ("PNP0F13"))
                    Name (_CRS, ResourceTemplate () { IRQNoFlags () { 12 } })
                }
                Device (COM1)
                {
                    Name (_HID, EisaId ("PNP0501"))
                    Name (_UID, 1)
                    Name (_CRS, ResourceTemplate () { IO (Decode16, 0x3F8, 0x3F8, 8, 8) IRQNoFlags () { 4 } })
                }
                Device (RTC)
                {
                    Name (_HID, EisaId ("PNP0B00"))
                    Name (_CRS, ResourceTemplate () { IO (Decode16, 0x70, 0x70, 1, 2) IRQNoFlags () { 8 } })
                }
                Device (PIC)
                {
                    Name (_HID, EisaId ("PNP0000"))
                    Name (_CRS, ResourceTemplate () { IO (Decode16, 0x20, 0x20, 1, 2) IO (Decode16, 0xA0, 0xA0, 1, 2) IO (Decode16, 0x4D0, 0x4D0, 1, 2) IRQNoFlags () { 2 } })
                }
                Device (TIMR)
                {
                    Name (_HID, EisaId ("PNP0100"))
                    Name (_CRS, ResourceTemplate () { IO (Decode16, 0x40, 0x40, 1, 4) IRQNoFlags () { 0 } })
                }
                Device (SPKR)
                {
                    Name (_HID, EisaId ("PNP0800"))
                    Name (_CRS, ResourceTemplate () { IO (Decode16, 0x61, 0x61, 1, 1) })
                }
                Device (PWR)                                     // Register der Energieverwaltung
                {
                    Name (_HID, EisaId ("PNP0C02"))
                    Name (_CRS, ResourceTemplate () { IO (Decode16, 0x600, 0x600, 1, 0x10) IO (Decode16, 0xCF9, 0xCF9, 1, 1) })
                }
            }
        }
    }
}
