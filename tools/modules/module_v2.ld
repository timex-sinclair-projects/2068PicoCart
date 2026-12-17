ENTRY(entry)
SECTIONS {
 . = 0;
 .text : { KEEP(*(.text.entry)) *(.text*) *(.rodata*) }
 . = ALIGN(4);
 .data : { *(.data*) }
 . = ALIGN(4);
 __image_end = .;
 .bss (NOLOAD) : { . = ALIGN(16); *(.bss*) *(COMMON) . = ALIGN(16); }
 __memory_end = .;
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.eh_frame*) }
}
