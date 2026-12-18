/* popup.ld - pop-up apps (CPK_KIND_POPUP) run in the input slot: the same layout as input.ld */
/* input.ld - Dock component linker script: a keyboard / input method (resident)
   The component runs from internal flash at 0x080fc800 (the Dock copies / unpacks it there); .data / .bss live in the
   RAM window 0x20017a00 (1 KB). Image = component header (64 B, sdk/lib/crt0.c) + code + rodata + .data initial values. */
ENTRY(cdk_header)

MEMORY
{
    SLOT (rx)  : ORIGIN = 0x080fc800, LENGTH = 12K
    WRAM (rwx) : ORIGIN = 0x20017a00, LENGTH = 0x400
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
