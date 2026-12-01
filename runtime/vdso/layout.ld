PHDRS {
  load PT_LOAD FILEHDR PHDRS FLAGS(5);
  dynamic PT_DYNAMIC FLAGS(4);
}
SECTIONS {
  . = SIZEOF_HEADERS;
  .hash : { *(.hash) } :load
  .gnu.hash : { *(.gnu.hash) }
  .dynsym : { *(.dynsym) }
  .dynstr : { *(.dynstr) }
  .gnu.version : { *(.gnu.version) }
  .gnu.version_d : { *(.gnu.version_d) }
  .dynamic : { *(.dynamic) } :load :dynamic
  .text : { *(.text*) } :load
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
PROVIDE_HIDDEN(browser_clock_deadline = 0x1000);
ASSERT(ADDR(.text) + SIZEOF(.text) <= 4096, "vDSO exceeds one guest page")
VERSION { LINUX_2.6.39 { global: __kernel_clock_gettime; local: *; }; }
