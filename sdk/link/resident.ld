/* resident.ld - Dock component linker script: a resident (service / audio filter)
   The component runs from internal flash at 0x080eb000 (the Dock copies / unpacks it there); .data / .bss live in the
   RAM window 0x20017200 (2 KB). Image = component header (64 B, sdk/lib/crt0.c) + code + rodata + .data initial values. */
ENTRY(cdk_header)

MEMORY
{
    SLOT (rx)  : ORIGIN = 0x080eb000, LENGTH = 20K
    WRAM (rwx) : ORIGIN = 0x20017200, LENGTH = 0x800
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
