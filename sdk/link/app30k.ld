/* app30k.ld - an app with the whole 30 KB RAM window as static RAM (e.g. lent to the decoder services); the canvas keeps 16 rows.
   Makefile: main_LDS := ../../sdk/link/app30k.ld. Image = component header (64 B) + code + rodata + .data. */
ENTRY(cdk_header)

MEMORY
{
    SLOT (rx)  : ORIGIN = 0x080d0000, LENGTH = 108K
    WRAM (rwx) : ORIGIN = 0x20001e00, LENGTH = 0x7800
}

SECTIONS
{
    .text :
    {
        KEEP(*(.cdk_header))
        ASSERT(. == ORIGIN(SLOT) + 64, "the component header must be first and 64 bytes");
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > SLOT

    .ARM.exidx : { *(.ARM.exidx*) } > SLOT

    .data : ALIGN(4)
    {
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > WRAM AT > SLOT
    _sidata = LOADADDR(.data);

    .bss (NOLOAD) : ALIGN(4)
    {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > WRAM

    _ram_size = _ebss - _sdata;


    /DISCARD/ : { *(.ARM.attributes) *(.comment) *(.init*) *(.fini*) }
}
