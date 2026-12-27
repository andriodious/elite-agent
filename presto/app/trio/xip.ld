/* A3000 code and Pico maths execute in flash. Only writable data and BSS
   occupy the PSRAM region provided by the A3000 plugin loader. */

MEMORY
{
    SLOT(rx) : ORIGIN = APP_SLOT_XIP, LENGTH = 1M
    RAM(rwx) : ORIGIN = APP_RAM_BASE, LENGTH = APP_RAM_SIZE
}

SECTIONS
{
    .text : {
        KEEP(*(.app_header))
        *(EXCLUDE_FILE(*libgcc.a: *libm.a: *libc.a:) .text*)
        /* Arm GNU 14.2 ships libm members in different orders on Darwin and Linux.
           Keep B94's function addresses identical on both build hosts. */
        *libm.a:(.text.fmin)
        *libm.a:(.text.__fpclassifyd)
        *libm.a:(.text.lround)
        *(.text*)
        *(.time_critical*)
        *(.rodata*)
        . = ALIGN(4);
    } > SLOT
    .ARM.exidx : { *(.ARM.exidx* .gnu.linkonce.armexidx.*) } > SLOT
    .data : {
        *(.data*)
        . = ALIGN(4);
    } > RAM AT > SLOT
    __app_data_load = LOADADDR(.data);
    __app_data_size = SIZEOF(.data);
    .bss (NOLOAD) : {
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
    } > RAM
    __app_bss_size = SIZEOF(.bss);
    __app_end = LOADADDR(.data) + SIZEOF(.data);
    __app_ram_base = ORIGIN(RAM);
    /DISCARD/ : { *(.init) *(.fini) *(.init_array*) *(.fini_array*) *(.preinit_array*) *(.comment) }
}
