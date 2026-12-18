/* app.ld - Dock component linker script: a normal app (foreground, one at a time)
   The component runs from internal flash at 0x080d0000 (the Dock copies / unpacks it there); .data / .bss live in the
   RAM window 0x20001e00 (30 KB, the LCD canvas tail lent while the app runs; drawing with gfx->canvas_open uses the first 16 rows). Image = component header (64 B, sdk/lib/crt0.c) + code + rodata + .data initial values. */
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
