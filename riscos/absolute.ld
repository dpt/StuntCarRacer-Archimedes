ENTRY(_start)
SECTIONS
{
  . = 0x8000;
  .text   : { *(.init) *(.text .text.*) *(.rodata .rodata.*) }
  .data   : { *(.data .data.*) . = ALIGN(4); }
  __bss_start = .;
  .bss    : { *(.bss .bss.*) *(COMMON) . = ALIGN(4); }
  __bss_end = .;
  /DISCARD/ : { *(.ARM.*) *(.comment) *(.note*) }
}
