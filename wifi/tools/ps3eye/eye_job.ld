/* Wifi.elf 0.4.37 job arena: 0x001EBB80, 256 KiB (from /exec/status "arena"). */
ENTRY(run)
PHDRS { all PT_LOAD FLAGS(7); }
SECTIONS
{
  . = 0x001EBB80;
  .text : { *(.text.run) *(.text .text.*) } :all
  .rodata : { *(.rodata .rodata.*) } :all
  .data : { *(.data.cfg) *(.data .data.*) *(.sdata .sdata.*) } :all
  .bss : { *(.sbss .sbss.*) *(.bss .bss.*) *(COMMON) } :all
  /DISCARD/ : { *(.MIPS.abiflags) *(.reginfo) *(.pdr) *(.comment) *(.gnu.attributes) *(.eh_frame) }
}
