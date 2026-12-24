/* one block, read and executed in place */
ENTRY(gf_head)
SECTIONS {
  . = 0;
  .image : { KEEP(*(.gf_head)) *(.text .text.*) . = ALIGN(64); *(.rodata .rodata.*) . = ALIGN(16); *(.data.rel.ro .data.rel.ro.* .data .data.*) *(.got .got.plt) *(.bss .bss.* COMMON) . = ALIGN(16); QUAD(0) QUAD(0) }
  .rela.dyn : { *(.rela.*) }
  .dynamic : { *(.dynamic) }
  /DISCARD/ : { *(.eh_frame .eh_frame.*) *(.comment) *(.note .note.*) *(.interp) }
}
