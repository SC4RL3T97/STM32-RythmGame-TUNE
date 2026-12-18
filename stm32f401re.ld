ENTRY(Reset_Handler)
MEMORY {
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = DEFINED(all_songs_flash) ? 512K : 256K
    RAM (rwx)   : ORIGIN = 0x20000000, LENGTH = 96K
}
_stack_top = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
    .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
    .text (DEFINED(all_songs_flash) ? 0x0800C000 : .) : { *(.text*) *(.rodata*) . = ALIGN(4); } > FLASH
    .data : { _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT > FLASH
    _sidata = LOADADDR(.data);
    .bss (NOLOAD) : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.eh_frame*) }
}
ASSERT(_ebss <= _stack_top - 4096, "Less than 4 KiB left for stack")
