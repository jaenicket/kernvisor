ENTRY(_start)
SECTIONS {
  . = 2M;
  _kstart = .;
  .text : { KEEP(*(.mb2)) *(.text .text.*) }
  _krodata = .;
  .rodata : ALIGN(4096) { *(.rodata .rodata.*) }
  .tpm : ALIGN(4096) { _tpms = .; *libtpm.a:*(.data .data.* .bss .bss.* COMMON) . = ALIGN(64); _tpme = .; }   /* alle Variablen der TPM-Referenz, tpm.c tauscht sie je VM aus */
  .gate : ALIGN(4096) { _gates = .; *(.gate) _gatee = .; }          /* sichtbar auch bei eingeschalteten Seitentabellen des TPM, siehe tpm.c */
  .data : ALIGN(4096) { *(.data .data.*) }
  .bss : ALIGN(4096) { *(.bss .bss.* COMMON) }
  _kend = .;
  /DISCARD/ : { *(.note*) *(.eh_frame*) *(.comment) }
}
